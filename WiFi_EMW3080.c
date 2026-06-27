#if ( WIFI_PRESENT_ABSENT == WIFI_PRESENT)

#include "WiFi_EMW3080.h"
#include "SerialCommunication.h"
#include "Lcd8bit20x4.h"
#include "MyDelay.h"
#include "MyFunc.h"
#include <string.h>
#include <stdio.h>
#include "PC_Communication.h"
#include "Command.h"

#if (WIFI_MODE == WIFI_MODE_TCP_CLIENT)
	#include "WiFi_EMW3080_TCP_Client.h"
	#ifdef WIFI_CLIENT_MQTT
		#include "MyMqtt_WiFi_EMW3080.h"
	#endif
#elif (WIFI_MODE == WIFI_MODE_TCP_SERVER)
	#include "WiFi_EMW3080_TCP_Server.h"
#endif

extern WWDG_HandleTypeDef hwwdg;

uint8_t WifiStatus = 1;

struct ip_port Server;
char WiFi_SSID_Name[33];
char WiFi_SSID_Password[33];

_Bool WifiDataModeFlag = TRUE;	//Flag to indicate WiFi in data mode of not

uint8_t WifiRxByte;
static uint16_t WifiRxCounter;
uint16_t bytes_available;

uint8_t WifiErrCounter=0;
uint8_t WifiCommandTimeOutCounter=0;
uint16_t WifiLastDataRxB4MilliSec;
uint16_t WiFi_EMW3080_Sleep_Sec = 2;
static uint8_t WifiRxBuff[WIFI_RX_BUFF_SIZE];
uint8_t wifi_localBuff[WIFI_RX_BUFF_SIZE];

char expectedResponse[32];  // String we are waiting for (e.g., "OK", "ERROR", "+WEVENT:STATION_UP")
uint8_t nextStateOnSuccess;  // State to go to when expected response is found
uint8_t nextStateOnFail;		// State to go to when response is other than expected.
uint8_t nextStateOnTimeOut;  // State to go to on timeout (optional, can reuse same as retry)
uint32_t ResponseWaitTill;      // Timeout in milliseconds

//variable not required for main application
uint16_t WifiLastServerRxB4Sec = 0;	//last server connection before x sec


// Read the current counter (atomic read with interrupt disable)
//uint16_t wifi_get_rx_counter(void);

// Copy data from the buffer into a user buffer, and remove it
//int wifi_read_rx_buffer(uint8_t *dest, int max_len);

// Clear the buffer (optional)
//void wifi_clear_rx_buffer(void);

void WiFiOperation()
{
	if (WifiLastDataRxB4MilliSec > 20)	//after 10mS of data silence
	{
		// At the start of processing in the main loop
		__disable_irq();
		bytes_available = WifiRxCounter;
		if (bytes_available > 0) {
			// Copy the entire received data to a local buffer (e.g., localBuff)
			memcpy(wifi_localBuff, WifiRxBuff, bytes_available);
			wifi_localBuff[bytes_available] = '\0'; // null-terminate for string functions
			// clear the global counter
			WifiRxCounter = 0;
			WifiRxBuff[0] = '\0';
		}
		__enable_irq();
	}
	
	#if (WIFI_MODE == WIFI_MODE_TCP_CLIENT)
		wifi_TCP_Client_Operation();
	#elif (WIFI_MODE == WIFI_MODE_TCP_SERVER)
		wifi_TCP_Server_Operation();
	#endif

}

void ParseWifiRxPacket(uint8_t* dataPtr, uint16_t len)
{
	/*if(Wifi_DebugFlag == MY_TRUE)
	{	sendPacketDebug ("WiFi>" , (char*)dataPtr, len);
	}*/
	#ifdef INC_MODBUSMASTER_H_	//PLC IS MASTER SO IT HAS CHECK RESPONSE

		parseModbusRTU_Response(dataPtr, len);

	#endif

	#ifdef INC_MODBUS_SLAVE_H_	//PLC IS SLAVE SO IT HAS TO RESPOND
		mbAdu.senderID = MODBUS_SENDER_WIFI;

		parseModbusTCP(dataPtr, len);

		SendPacketWifi(modbusResponse.msg, modbusResponse.length);

		if(modbusResponse.length == 0)
			sendPacketDebug ("WiFi<" , "ZERO RESPONSE", 13);

		if(Wifi_DebugFlag == MY_TRUE)
		{	sendPacketDebug("WiFi<" , modbusResponse.msg, modbusResponse.length);
		}
		//task complete. Reset buffer
		modbusResponse.length = 0;
	#endif

	#ifdef WIFI_CLIENT_MQTT
		// Copy payload to MQTT receive buffer
		mqtt_rx_len = len;
		if (mqtt_rx_len < sizeof(mqtt_rx_buf)) {
			memcpy(mqtt_rx_buf, dataPtr, mqtt_rx_len);
			mqtt_rx_ready = true;
		}
	#endif
}

void SendAtCommand(char* command)
{
	if(strcmp(command,"+++") == 0)
	{	MyDelayMS(100);
		SendStringWifi("+++");
		MyDelayMS(100);
		WifiDataModeFlag = FALSE;
	}
	else if(WifiDataModeFlag == TRUE)
	{	MyDelayMS(100);
		SendStringWifi("+++");
		MyDelayMS(100);
		WifiDataModeFlag = FALSE;
		SendStringWifi(command);
	}
	else
	{	SendStringWifi(command);
	}
}

void SendStringWifi (char *string)
{
	#ifdef MY_WATCH_DOG
			HAL_WWDG_Refresh(&hwwdg);
		#endif
	HAL_UART_Transmit(WIFI_UART, (uint8_t *)string, strlen (string), HAL_MAX_DELAY);
	#ifdef MY_WATCH_DOG
			HAL_WWDG_Refresh(&hwwdg);
		#endif

}
void SendPacketWifi(char* buff, uint16_t len)
{
	HAL_UART_Transmit(WIFI_UART, (uint8_t*) buff , len , 1000);
	
}

void ConfigureWaitForResponseParameters(const char* expected, uint8_t StateOnSuccess, uint8_t StateOnFail, uint8_t StateOnTimeOut, uint32_t timeoutMs) {
    strncpy(expectedResponse, expected, sizeof(expectedResponse) - 1);
    expectedResponse[sizeof(expectedResponse) - 1] = '\0';
    nextStateOnSuccess = StateOnSuccess;
    nextStateOnFail = StateOnFail;
    nextStateOnTimeOut = StateOnTimeOut;
    ResponseWaitTill = HAL_GetTick() + timeoutMs;

    #if (WIFI_MODE == WIFI_MODE_TCP_SERVER)
    	WifiStatus = WIFI_STAGE_SM_S_WAIT_RESPONSE;
	#elif (WIFI_MODE == WIFI_MODE_TCP_CLIENT)
    	WifiStatus = WIFI_STAGE_SM_C_WAIT_RESPONSE;
    #endif
}

void WifiRxISR()
{
	if (WifiRxCounter < WIFI_RX_BUFF_SIZE) {
			WifiRxBuff[WifiRxCounter++] = WifiRxByte;
	} else {
			// overflow – discard or handle
			WifiRxCounter = 0; // reset to avoid overflow
	}
	HAL_UART_Receive_IT( WIFI_UART , &WifiRxByte , 1);//MAKE RECEIVER READY TO RECEIVE ANOTHER BYTE

	//WHATEVER RECEIVED TRANSMIT IT FOR TESTING PURPOSE (NULL MODEM CONFIGURATION)
	//HAL_UART_Transmit(WIFI_UART, &WifiRxByte, 1, 1);

	WifiLastDataRxB4MilliSec = 0;
}
void MX_WIFI_UART_Init(void)
{
  huart1.Instance = USART1;
  huart1.Init.BaudRate = MyPcBaudRate;
  huart1.Init.WordLength = UART_WORDLENGTH_8B;
  huart1.Init.StopBits = UART_STOPBITS_1;
  huart1.Init.Parity = UART_PARITY_NONE;
  huart1.Init.Mode = UART_MODE_TX_RX;
  huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart1.Init.OverSampling = UART_OVERSAMPLING_16;
  huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart1) != HAL_OK)
  {
    Error_Handler();
  }
  HAL_UART_Receive_IT(&huart1,&WifiRxByte,1);
}

/*
_Bool mqtt_data_available_flag = FALSE;
_Bool WifiDataModeFlag = TRUE;	//Flag to indicate WiFi in data mode of not

uint8_t WifiRxByte;
uint16_t WifiRxCounter;
uint8_t WifiErrCounter=0;
uint16_t WifiLastDataRxB4MilliSec;
uint8_t WifiRxBuff[WIFI_RX_BUFF_SIZE];
char WiFi_SSID_Name[33];
char WiFi_SSID_Password[33];

struct ip_port Server;

void WiFiOperation()
{
	static uint8_t WifiPrevStatus = 22;
	static uint8_t WifiNoResponseCounter = 0;

		#ifdef MY_WATCH_DOG
			HAL_WWDG_Refresh(&hwwdg);
		#endif
	
	if(WifiPrevStatus != WifiStatus)
	{
		WifiPrevStatus = WifiStatus;
	}

	if (WifiLastDataRxB4MilliSec > 10)	//after 10mS of data silence
	{
		if(WifiRxCounter > 0)
		{
			if(searchString((char*)WifiRxBuff,"ERROR") != -1)
			{
				WifiErrCounter++;
				if(WifiErrCounter > 5)
				{	WifiStatus = WIFI_STAGE_RESET_PULSE_HI;
					WifiErrCounter = 0;
				}
			}
		}

		switch(WifiStatus){

		case WIFI_STAGE_AT_COMMAND:	//wifi stage AT command to send
			  SendAtCommand("AT+UARTE=OFF\r");
			  WifiLastDataRxB4MilliSec = 0;
			  WifiStatus = WIFI_STAGE_AT_RESPONSE;
			break;

		case WIFI_STAGE_AT_RESPONSE: //check AT response
			if (WifiLastDataRxB4MilliSec > 5000) //Response Time Out
				{
					WifiStatus = WIFI_STAGE_AT_COMMAND;
					WifiNoResponseCounter++;
					if(WifiNoResponseCounter > 1)
					{	WifiStatus = WIFI_STAGE_RESET_PULSE_HI;
						WifiNoResponseCounter = 0;
					}
				}
				else if(searchString((char*)WifiRxBuff,"OK") != -1)
				{
					WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;
					WifiNoResponseCounter = 0;
				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_DATA_TX_RX;
				}
			break;

		case WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND:
			strcpy(PasteBuff,"AT+WJAP=");
			strcat(PasteBuff,WiFi_SSID_Name);
			strcat(PasteBuff,",");
			strcat(PasteBuff,WiFi_SSID_Password);
			strcat(PasteBuff,"\r");
			SendAtCommand(PasteBuff);
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_RESPONSE;
			break;

		case WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
				#if(WIFI_MODE == WIFI_TCP_CLIENT)
				{		WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
				}
				#elif(WIFI_MODE == WIFI_TCP_SERVER)
				{		WifiStatus = WIFI_STAGE_CHECK_SELF_IP_COMMAND;
				}
				#elif(WIFI_MODE == WIFI_MQTT_CLIENT)
				{		WifiStatus = WIFI_STAGE_MQTT_SOCKET;
				}
				#endif
			}
			break;
		#if(WIFI_MODE == WIFI_MQTT_CLIENT)
		case WIFI_STAGE_MQTT_SOCKET:
			//SendAtCommand("AT+MQTTSOCK=test.mosquitto.org,1883\r");
			SendAtCommand("AT+MQTTSOCK=192.168.1.21,1883\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_SOCKET_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_SOCKET_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_CLIENT_ID;
			}
		break;
		case WIFI_STAGE_MQTT_CLIENT_ID:
			SendAtCommand("AT+MQTTCID=NODE_001\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_CLIENT_ID_RESPONSE;
		break;	
		case WIFI_STAGE_MQTT_CLIENT_ID_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_KEEPALIVE;
			}
		break;
		case WIFI_STAGE_MQTT_KEEPALIVE:
			SendAtCommand("AT+MQTTKEEPALIVE=60\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_KEEPALIVE_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_KEEPALIVE_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_RECONNECT;
			}
		break;
		case WIFI_STAGE_MQTT_RECONNECT:
			SendAtCommand("AT+MQTTRECONN=ON\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_RECONNECT_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_RECONNECT_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_EVENT_ENABLE;
			}
		break;
		case WIFI_STAGE_MQTT_EVENT_ENABLE:
			SendAtCommand("AT+MQTTEVENT=ON\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_EVENT_ENABLE_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_EVENT_ENABLE_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_START;
			}
		break;
		case WIFI_STAGE_MQTT_START:
			SendAtCommand("AT+MQTTSTART\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_START_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_START_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_SUBSCRIBE;
			}
		break;
		case WIFI_STAGE_MQTT_SUBSCRIBE:
			SendAtCommand("AT+MQTTSUB=0,factory/node01/cmd,0\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_MQTT_SUBSCRIBE_RESPONSE;
		break;
		case WIFI_STAGE_MQTT_SUBSCRIBE_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				WifiStatus = WIFI_STAGE_MQTT_PUBLISH_DATA;
			}
		break;
		case WIFI_STAGE_MQTT_PUBLISH_DATA:
			if(mqtt_data_available_flag == TRUE)
			{	SendAtCommand("AT+MQTTPUB=factory/node01/temp,0\r");
				WifiLastDataRxB4MilliSec = 0;
				WifiStatus = WIFI_STAGE_MQTT_PUBLISH_DATA_RESPONSE;
			}
		break;
		case WIFI_STAGE_MQTT_PUBLISH_DATA_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				HAL_Delay(1);
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{	HAL_Delay(1);
				mqtt_data_available_flag = FALSE;
				WifiStatus = WIFI_STAGE_MQTT_PUBLISH_DATA;
			}
		break;
		
		#endif
		
		case WIFI_STAGE_SET_SELF_IP_COMMAND:
			sprintf(PasteBuff,"AT+WJAPIP=%d.%d.%d.%d\r",
					Server.Ip[0],
					Server.Ip[1],
					Server.Ip[2],
					Server.Ip[3]);
			
			SendAtCommand(PasteBuff);
		
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_CHECK_SELF_IP_COMMAND;
			break;
		case WIFI_STAGE_CHECK_SELF_IP_COMMAND:
			SendAtCommand("AT+WJAPIP?\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_CHECK_SELF_IP_RESPONSE;
			break;
		case WIFI_STAGE_CHECK_SELF_IP_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
				for(uiTemp=0 ; WifiRxBuff[uiTemp] != ':'; uiTemp++);
				uiTemp++;
				bTemp = FALSE;
				for(Server.Ip[0] = 0 ; WifiRxBuff[uiTemp] != '.'; uiTemp++)
				{	if(WifiRxBuff[uiTemp] < '0' || WifiRxBuff[uiTemp] > '9')
					{	bTemp = TRUE;
					}
					Server.Ip[0] *= 10;
					Server.Ip[0] += WifiRxBuff[uiTemp]-48;
				}
				uiTemp++;
				for(Server.Ip[1] = 0 ; WifiRxBuff[uiTemp] != '.'; uiTemp++)
				{	if(WifiRxBuff[uiTemp] < '0' || WifiRxBuff[uiTemp] > '9')
					{	bTemp = TRUE;
					}
					Server.Ip[1] *= 10;
					Server.Ip[1] += WifiRxBuff[uiTemp]-48;
				}
				uiTemp++;
				for(Server.Ip[2] = 0 ; WifiRxBuff[uiTemp] != '.'; uiTemp++)
				{	if(WifiRxBuff[uiTemp] < '0' || WifiRxBuff[uiTemp] > '9')
					{	bTemp = TRUE;
					}
					Server.Ip[2] *= 10;
					Server.Ip[2] += WifiRxBuff[uiTemp]-48;
				}
				uiTemp++;
				for(Server.Ip[3] = 0 ; WifiRxBuff[uiTemp] != ','; uiTemp++)
				{	if(WifiRxBuff[uiTemp] < '0' || WifiRxBuff[uiTemp] > '9')
					{	bTemp = TRUE;
					}
					Server.Ip[3] *= 10;
					Server.Ip[3] += WifiRxBuff[uiTemp]-48;
				}
				uiTemp++;
				if(bTemp == TRUE)
					WifiStatus = WIFI_STAGE_CHECK_SELF_IP_COMMAND;//WIFI_STAGE_AT_COMMAND;
				else
				{	
					#if (WIFI_MODE == WIFI_TCP_CLIENT)
						WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
					#else
						WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
					#endif
				}
			}
			break;
		case WIFI_STAGE_START_TCP_SERVER_COMMAND:
			//sprintf(PasteBuff,"AT+CIPSTART=1,tcp_client,%d.%d.%d.%d,%d\r",
			SendAtCommand("AT+CIPSTART=1,tcp_server,1001\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_START_TCP_SERVER_RESPONSE;
			break;
		case WIFI_STAGE_START_TCP_SERVER_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
			//	WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
				WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
			}
			else
				MyDelayMS(1000);
			break;
		
		case WIFI_STAGE_NETWORK_QUERY_COMMAND:
			SendAtCommand("AT+WJAPS\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_NETWORK_QUERY_RESPONSE;
			break;

		case WIFI_STAGE_NETWORK_QUERY_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
			{
				WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;//WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"STATION_UP") != -1)
			{
				WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;
			}
			break;

		case WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND:
			SendAtCommand("AT+CIPSTOP=1\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_RESPONSE;
			break;

		case WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
				#if (WIFI_MODE == WIFI_TCP_CLIENT)
					WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
				#else
					WifiStatus = WIFI_STAGE_CHECK_SELF_IP_COMMAND;//WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
				#endif
			}
			break;

		case WIFI_STAGE_STATION_MODE_TCP_SERVER_COMMAND:
			SendAtCommand("AT+CIPSTART=1,tcp_server,1001\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
			
			break;
		case WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND:
			sprintf(PasteBuff,"AT+CIPSTART=0,tcp_client,%d.%d.%d.%d,%d\r",
					Server.Ip[0],
					Server.Ip[1],
					Server.Ip[2],
					Server.Ip[3],
					Server.Port);
			
			SendAtCommand(PasteBuff);
			
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_RESPONSE;
			break;

		case WIFI_STAGE_STATION_MODE_TCP_CLIENT_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"SERVER,CLOSED") != -1)
			{
				WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"SERVER,CONNECTED") != -1)
			{
				WifiStatus = WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
			}
			break;

		case WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND:
			SendAtCommand("AT+CIPRECVCFG=1\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_ENABLE_AUTO_RECEIVE_RESPONSE;
			break;

		case WIFI_STAGE_ENABLE_AUTO_RECEIVE_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
				WifiStatus = WIFI_STAGE_DATA_MODE_COMMAND;
			}
			break;

		case WIFI_STAGE_DATA_MODE_COMMAND:
			SendAtCommand("AT+CIPSENDRAW\r");
			WifiLastDataRxB4MilliSec = 0;
			WifiStatus = WIFI_STAGE_DATA_MODE_RESPONSE;
			break;

		case WIFI_STAGE_DATA_MODE_RESPONSE:
			if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
			{
				WifiStatus = WIFI_STAGE_AT_COMMAND;
			}
			else if(searchString((char*)WifiRxBuff,"OK") != -1)
			{
				WifiStatus = WIFI_STAGE_DATA_TX_RX;
				WifiDataModeFlag = TRUE;
			}
			break;

		case WIFI_STAGE_DATA_TX_RX:
			if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,DISCONNECTED") != -1)
			{
				WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
			}
			//+CIPEVENT:SOCKET,1,8,
			else if(searchString((char*)WifiRxBuff,"+CIPEVENT:SOCKET") != -1)
			{
				//if received via wifi, packet looks like this -> +CIPEVENT:SOCKET,1,9,[0,1*183]<CR><LF>
				uiTemp = searchString((char*)WifiRxBuff,"+CIPEVENT:SOCKET,1,");	//move till second comma and the the number of byte to receive

				if(uiTemp > 0)
				{
					MyU64Temp1.i[0] = 0;
					for( ; WifiRxBuff[uiTemp] != ','; uiTemp++)
					{
						MyU64Temp1.i[0] *= 10;
						MyU64Temp1.i[0] += WifiRxBuff[uiTemp] - 48;
					}
					++uiTemp;	//original message is one after comma
					#if (WIFI_MODE == WIFI_TCP_CLIENT)
						//IF MODULE AS A CLIENT
						strcpy((char*)&PC_RxBuff,(char*)&WifiRxBuff[uiTemp]);
					#else
						//IF MODULE AS A SERVER
						//from software command is comming like this: {01GDT}\r\n" ; hence add to 1 after comma
						
						for( ; WifiRxBuff[uiTemp] != '{'; uiTemp++)
						{
							MyU64Temp1.i[0] *= 10;
							MyU64Temp1.i[0] += WifiRxBuff[uiTemp] - 48;
						}
						++uiTemp;	//original message is one after comma
						//from software command is comming like this: {01GDT}\r\n" ; hence add to 1 after {
						strcpy((char*)&PC_RxBuff,(char*)&WifiRxBuff[uiTemp]);
					#endif
					PC_Flag.Command = TRUE;
				}
				else
				{
					
				}
			}
			else if(strlen((char*)WifiRxBuff) > 0)
			{
				
			}
			break;
		case WIFI_STAGE_RESET_PULSE_HI:
			//HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_SET);
			MyDelayMS(2000);
			//HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_RESET);

			WifiStatus = WIFI_STAGE_AT_COMMAND;
			WifiLastDataRxB4MilliSec = 0;	//delay for 100mS
			break;
		case WIFI_STAGE_RESET_PULSE_LOW:
			HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
			WifiStatus = WIFI_STAGE_AT_COMMAND;
			break;
		}
		WifiRxCounter = 0;
		WifiRxBuff[WifiRxCounter] = '\0';
	}
}


void SendStringWifi (char *string)
{
	#ifdef MY_WATCH_DOG
			HAL_WWDG_Refresh(&hwwdg);
		#endif
	HAL_UART_Transmit(WIFI_UART, (uint8_t *)string, strlen (string), HAL_MAX_DELAY);
	#ifdef MY_WATCH_DOG
			HAL_WWDG_Refresh(&hwwdg);
		#endif
	
}

*/

uint16_t wifi_get_rx_counter(void) {
    uint16_t cnt;
    __disable_irq();
    cnt = WifiRxCounter;
    __enable_irq();
    return cnt;
}

int wifi_read_rx_buffer(uint8_t *dest, int max_len) {
    int bytes_copied = 0;
    __disable_irq();
    if (WifiRxCounter > 0) {
        bytes_copied = (max_len < WifiRxCounter) ? max_len : WifiRxCounter;
        memcpy(dest, WifiRxBuff, bytes_copied);
        // Remove the copied data
        memmove(WifiRxBuff, WifiRxBuff + bytes_copied, WifiRxCounter - bytes_copied);
        WifiRxCounter -= bytes_copied;
    }
    __enable_irq();
    return bytes_copied;
}

void wifi_clear_rx_buffer(void) {
    __disable_irq();
    WifiRxCounter = 0;
    WifiRxBuff[0] = '\0';
    __enable_irq();
}

#endif

