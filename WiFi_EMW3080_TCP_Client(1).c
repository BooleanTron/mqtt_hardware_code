#include "WiFi_EMW3080.h"

#ifdef INC_WIFI_EMW3080_TCP_CLIENT_H_

#include "WiFi_EMW3080_TCP_Client.h"
#include "string.h"
#include "MyDelay.h"
#include "ProjectVariable.h"
#include "ProjectMMU.h"
#include "MyFunc.h"
#include <stdio.h>

#ifdef WIFI_CLIENT_MQTT
	#include "MQTTClient.h"
	#include "Network.h"
	#include "Timer.h"
	#include "MyMqtt_WiFi_EMW3080.h"

	//bool MQTT_DataReceiveFlag = MY_FALSE;
	uint16_t MQTT_DataReceiveLength;

	uint8_t MQTT_RxBuff[MQTT_RX_BUFF_SIZE];
	bool mqtt_initialised = FALSE;
	Network network;
	MQTTClient client;
	unsigned char sendBuf[2048];
	unsigned char readBuf[2048];

	bool mqtt_active = FALSE;

#endif

char *p;

void wifi_TCP_Client_Operation()
{
	static uint8_t WifiPrevStatus = 255;

	if(WifiPrevStatus != WifiStatus)
	{
		WifiPrevStatus = WifiStatus;
		
	}

	if(bytes_available > 0)
	{
		if(searchString((char*)wifi_localBuff,"ERROR") != -1)
		{
			WifiErrCounter++;
			if(WifiErrCounter > 20)
			{	WifiStatus = WIFI_STAGE_SM_C_RESET_PULSE_HI;
				WifiErrCounter = 0;
			}
		}
		else if(searchString((char*)wifi_localBuff,"+WEVENT:STATION_DOWN") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_C_WAIT_FOR_CONNECTION ;
		}
		else if(searchString((char*)wifi_localBuff,"+WEVENT:STATION_UP") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING ;
		}
		/*else if(searchString((char*)wifi_localBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_C_DATA_TX_RX ;
		}*/
		else if(searchString((char*)wifi_localBuff,"+CIPEVENT:1,SERVER,DISCONNECTED") != -1)
		{
			//WifiStatus = CLIENT_MODE_WIFI_STAGE_STATION_MODE_TCP_CLIENT ;
			WifiStatus = WIFI_STAGE_SM_C_COMMAND_MODE_BEFORE_CONNECTION_ATTEMPT;
			/* below code shifted to WIFI_STAGE_SM_C_ENABLE_AUTO_RECEIVE
			#ifdef WIFI_CLIENT_MQTT
				mqtt_initialised = FALSE;
				mqtt_active = FALSE;
			#endif*/
		}
		else if(searchString((char*)wifi_localBuff,"+CIPEVENT:1,SERVER,CLOSED") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT ;
		}
		else if(searchString((char*)wifi_localBuff,"+WJAPS:-") != -1)	//if negative response like -1, -30
		{
			if(WiFi_EMW3080_Sleep_Sec < 1024)
				WiFi_EMW3080_Sleep_Sec *= 2;
			else
				WiFi_EMW3080_Sleep_Sec = 1024;

			//Turn off the module
			//HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_SET);
			ConfigureWaitForResponseParameters(	\
												"OK",\
												WIFI_STAGE_SM_C_RESET_PULSE_LOW, \
												WIFI_STAGE_SM_C_RESET_PULSE_LOW,\
												WIFI_STAGE_SM_C_RESET_PULSE_LOW,\
												(WiFi_EMW3080_Sleep_Sec*1000));
		}


		if(WifiPrevStatus != WifiStatus)
		{
			WifiPrevStatus = WifiStatus;
		}
	}

	switch(WifiStatus){

	case WIFI_STAGE_SM_C_WAIT_RESPONSE:
		// Search for the expected string
		if (searchString((char*)wifi_localBuff, expectedResponse) != -1) {
			// Success: clear buffer and go to next state
			//WifiRxCounter = 0;
			//WifiRxBuff[0] = '\0';
			WifiStatus = nextStateOnSuccess;
			WifiCommandTimeOutCounter = 0;
			break;
		}
		// other responses (like "ERROR")
		else {

			//break;
		}

		// Check for timeout
		if (ResponseWaitTill < HAL_GetTick()) {
			// Timeout occurred
			//WifiRxCounter = 0;
			//WifiRxBuff[0] = '\0';
			WifiCommandTimeOutCounter++;
			if(WifiCommandTimeOutCounter < 3)
			{
				WifiStatus = nextStateOnTimeOut;
			}
			else
			{
				WifiStatus = nextStateOnFail;
				WifiErrCounter++;
			}
		}
		break;

	case WIFI_STAGE_SM_C_COMMAND_MODE:
		SendAtCommand("+++");
		ConfigureWaitForResponseParameters(\
				"OK",\
				WIFI_STAGE_SM_C_AT_COMMAND, \
				WIFI_STAGE_SM_C_AT_COMMAND,\
				WIFI_STAGE_SM_C_AT_COMMAND,\
				100);
	break;

	case WIFI_STAGE_SM_C_AT_COMMAND:	//wifi stage AT command to send
		//SendAtCommand("AT+UARTE=OFF\r");
		SendAtCommand("AT+FWVER?\r");
		ConfigureWaitForResponseParameters(	\
				"OK",\
				WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD, \
				WIFI_STAGE_SM_C_COMMAND_MODE,\
				WIFI_STAGE_SM_C_AT_COMMAND,\
				5000);
	break;

	case WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD:
		strcpy(PasteBuff,"AT+WJAP=");
		strcat(PasteBuff,WiFi_SSID_Name);
		strcat(PasteBuff,",");
		strcat(PasteBuff,WiFi_SSID_Password);
		strcat(PasteBuff,"\r");
		SendAtCommand(PasteBuff);
		ConfigureWaitForResponseParameters(	\
					"OK",\
					WIFI_STAGE_SM_C_WAIT_FOR_CONNECTION, \
					WIFI_STAGE_SM_C_AT_COMMAND,\
					WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD,\
					10000);
		break;

	case WIFI_STAGE_SM_C_WAIT_FOR_CONNECTION:
		ConfigureWaitForResponseParameters(	\
									"+CIPEVENT:1,SERVER,CONNECTED",\
									WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING, \
									WIFI_STAGE_SM_C_AT_COMMAND,\
									WIFI_STAGE_SM_C_NETWORK_QUERY,\
									10000);
		break;

	case WIFI_STAGE_SM_C_NETWORK_QUERY:
		SendAtCommand("AT+WJAPS\r");
		ConfigureWaitForResponseParameters(	\
												"+CIPEVENT:1,SERVER,CONNECTED",\
												WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING, \
												WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD,\
												WIFI_STAGE_SM_C_NETWORK_QUERY,\
												10000);
		break;

	case WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING:
		SendAtCommand("AT+CIPSTOP=1\r");
		ConfigureWaitForResponseParameters(	\
							"OK",\
							WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT, \
							WIFI_STAGE_SM_C_NETWORK_QUERY,\
							WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING,\
							10000);
		break;

	case WIFI_STAGE_SM_C_COMMAND_MODE_BEFORE_CONNECTION_ATTEMPT:
			SendAtCommand("+++");
			ConfigureWaitForResponseParameters(\
					"OK",\
					WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT, \
					WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT,\
					WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT,\
					100);
		break;

	case WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT:
		sprintf(PasteBuff,"AT+CIPSTART=1,tcp_client,%d.%d.%d.%d,%d\r",
			Server.Ip[0],
			Server.Ip[1],
			Server.Ip[2],
			Server.Ip[3],
			Server.Port);
		SendAtCommand(PasteBuff);
		ConfigureWaitForResponseParameters(	\
							"SERVER,CONNECTED",\
							WIFI_STAGE_SM_C_ENABLE_AUTO_RECEIVE, \
							WIFI_STAGE_SM_C_NETWORK_QUERY,\
							WIFI_STAGE_SM_C_CONNECT_TO_TCP_CLIENT,\
							10000);
		break;

	case WIFI_STAGE_SM_C_ENABLE_AUTO_RECEIVE:
		WiFi_EMW3080_Sleep_Sec = 1;		//reload sleep sec to default for future error

		#ifdef WIFI_CLIENT_MQTT
			mqtt_initialised = FALSE;
			mqtt_active = FALSE;
			mqtt_state = MQTT_STATE_IDLE;
		#endif
		
		SendAtCommand("AT+CIPRECVCFG=1\r");
		ConfigureWaitForResponseParameters(	\
								"OK",\
								WIFI_STAGE_SM_C_DATA_TX_RX, \
								WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING,\
								WIFI_STAGE_SM_C_ENABLE_AUTO_RECEIVE,\
								10000);
		break;

	case WIFI_STAGE_SM_C_DATA_MODE:
		SendAtCommand("AT+CIPSENDRAW\r");
		ConfigureWaitForResponseParameters(	\
							"OK",\
							WIFI_STAGE_SM_C_DATA_TX_RX, \
							WIFI_STAGE_SM_C_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING,\
							WIFI_STAGE_SM_C_DATA_MODE,\
							10000);
		break;

	case WIFI_STAGE_SM_C_DATA_TX_RX:
		if(searchString((char*)wifi_localBuff,"+CIPEVENT:SOCKET") != -1)
		{
			//if received via wifi, packet looks like this -> +CIPEVENT:SOCKET,1,9,[0,1*183]<CR><LF>
			u16Temp = searchString((char*)wifi_localBuff,"+CIPEVENT:SOCKET,1,");	//move till second comma and the the number of byte to receive

			if(u16Temp > 0)
			{
				MyU64Temp1.i[0] = 0;
				for( ; wifi_localBuff[u16Temp] != ','; u16Temp++)
				{
					MyU64Temp1.i[0] *= 10;
					MyU64Temp1.i[0] += wifi_localBuff[u16Temp] - 48;
				}
				u16Temp++;	//original message is one after comma
				//activate below code to check the original message
				//if(WIFI_MASTER_DEBUG_FLAG > 0)
				//{	char *buf2 = pvPortMalloc(100*sizeof(char));
				//	sprintf (buf2, "\nWiFi Data> %s",&WifiRxBuff[u16Temp]);
				//	SEND_STRING_DEBUG_WITH_TS(buf2);
				//	vPortFree(buf2);
				//}
				if (u16Temp > 0 && (u16Temp + MyU64Temp1.i[0]) <= bytes_available) {
					ParseWifiRxPacket(&wifi_localBuff[u16Temp], MyU64Temp1.i[0]);
				}
			}
			else
			{
			}
		}
		else if(strlen((char*)wifi_localBuff) > 0)
		{
			/*if(Wifi_DebugFlag == MY_TRUE)
			{
				char *buf1 = pvPortMalloc(50*sizeof(char));
				sprintf (buf1, "WiFi> UNKNOWN RESPONSE RECVED");
				SEND_STRING_DEBUG_WITH_TS(buf1);
				vPortFree(buf1);
			}*/
			/*// Raw data received (MQTT response in transparent mode)
			#ifdef WIFI_CLIENT_MQTT
				MQTT_DataReceiveFlag = MY_TRUE;
				MQTT_DataReceiveLength = WifiRxCounter;
				memcpy(MQTT_RxBuff, WifiRxBuff, WifiRxCounter);
			#endif
			if(Wifi_DebugFlag == MY_TRUE) {
				SEND_STRING_DEBUG_WITH_TS("WiFi> RAW DATA (MQTT)");
			}*/
		}
		#ifdef WIFI_CLIENT_MQTT
			WiFi_Mqtt_Operation();
		#endif
		break;

	case WIFI_STAGE_SM_C_RESET_PULSE_HI:
		//HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_SET);
		ConfigureWaitForResponseParameters(	\
											"OK",\
											WIFI_STAGE_SM_C_RESET_PULSE_LOW, \
											WIFI_STAGE_SM_C_RESET_PULSE_LOW,\
											WIFI_STAGE_SM_C_RESET_PULSE_LOW,\
											2000);
	break;

	case WIFI_STAGE_SM_C_RESET_PULSE_LOW:
		//HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
		ConfigureWaitForResponseParameters(	\
											"OK",\
											WIFI_STAGE_SM_C_AT_COMMAND, \
											WIFI_STAGE_SM_C_AT_COMMAND,\
											WIFI_STAGE_SM_C_AT_COMMAND,\
											2000);
		//2000mS is for waiting module to boot
		break;

	case WIFI_STAGE_SM_C_RESET_FACTORY:
			SendAtCommand("AT+FACTORY\r");
			ConfigureWaitForResponseParameters(	\
										"OK",\
										WIFI_STAGE_SM_C_CHECK_STORED_SSID, \
										WIFI_STAGE_SM_C_COMMAND_MODE,\
										WIFI_STAGE_SM_C_RESET_FACTORY,\
										10000);
			break;

	case WIFI_STAGE_SM_C_CHECK_STORED_SSID:
					// After reset, query stored SSID
					SendAtCommand("AT+WJAP?\r");
					WifiStatus = WIFI_STAGE_SM_C_CHECK_STORED_SSID;
					ConfigureWaitForResponseParameters(	\
								"+WJAP:",\
								WIFI_STAGE_SM_C_CLEAR_STORED_SSID, \
								WIFI_STAGE_SM_C_COMMAND_MODE,\
								WIFI_STAGE_SM_C_CHECK_STORED_SSID,\
								10000);
			break;

	case WIFI_STAGE_SM_C_CLEAR_STORED_SSID:
		SendAtCommand("AT+WJAP=\"\"\r");
		ConfigureWaitForResponseParameters(	\
												"OK",\
												WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD, \
												WIFI_STAGE_SM_C_COMMAND_MODE,\
												WIFI_STAGE_SM_C_CONNECT_ROUTER_SSID_AND_PASSWORD,\
												10000);
		break;

	}
}
/*
void wifi_TCP_Client_Operation()
{
	{
		static uint8_t WifiPrevStatus = -1;

		if(WifiPrevStatus != WifiStatus)
		{
			WifiPrevStatus = WifiStatus;
			//DEBUG CODE starts
			if(Wifi_DebugFlag == MY_TRUE)
			{	char *buf = pvPortMalloc(20*sizeof(char));
				sprintf (buf, "WiFi> Status=%d", WifiStatus);
				SEND_STRING_DEBUG_WITH_TS(buf);
				vPortFree(buf);
			}
			//debug Code ends*
		}

		if (WifiLastDataRxB4MilliSec > 20)	//after 10mS of data silence
		{
			if(WifiRxCounter > 0)
			{
				if(Wifi_DebugFlag == MY_TRUE)
				{	SEND_STRING_DEBUG_WITH_TS ("WiFi> Rx: ");
					SEND_STRING_DEBUG_WO_TS((char*)WifiRxBuff);
				}

				if(searchString((char*)WifiRxBuff,"ERROR") != -1)
				{
					WifiErrCounter++;
					if(WifiErrCounter > 20)
					{	WifiStatus = WIFI_STAGE_RESET_PULSE_HI;
						WifiErrCounter = 0;
					}
				}
				else if(searchString((char*)WifiRxBuff,"+WEVENT:STATION_DOWN") != -1)
				{
					WifiStatus = WIFI_STAGE_RESET_PULSE_HI ;
				}
				else if(searchString((char*)WifiRxBuff,"+WEVENT:STATION_UP") != -1)
				{
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND ;
				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,DISCONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND ;

				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CLOSED") != -1)
				{
					WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND ;
				}

				if(WifiPrevStatus != WifiStatus)
				{
					WifiPrevStatus = WifiStatus;
					//DEBUG CODE starts
					if(Wifi_DebugFlag == MY_TRUE)
					{	char *buf = pvPortMalloc(20*sizeof(char));
						sprintf (buf, "WiFi> Status=%d", WifiStatus);
						SEND_STRING_DEBUG_WITH_TS(buf);
						vPortFree(buf);
					}
					//debug Code ends
				}
			}

			switch(WifiStatus){

			case WIFI_STAGE_AT_COMMAND:	//wifi stage AT command to send
				  //SendAtCommand("AT+UARTE=OFF\r");
				  SendAtCommand("AT+FWVER?\r");
				  WifiLastDataRxB4MilliSec = 0;
				  WifiStatus = WIFI_STAGE_AT_RESPONSE;
				break;

			case WIFI_STAGE_AT_RESPONSE: //check AT response
				if (WifiLastDataRxB4MilliSec > 5000) //Response Time Out
				{
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");
					}
					//may be the system is in data mode and is connected to server so bring the system into command mode
					SendAtCommand("+++");
					WifiStatus = WIFI_STAGE_AT_COMMAND;
					WifiErrCounter++;

				}
				else if(searchString((char*)WifiRxBuff,"OK") != -1)
				{
					WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;
				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
				{	//since we don't know which server it has connected or user has changed the server from HMI,
					//disconnect all connection and restart as per setting.
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;
				}
				break;

			case WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND:
				strcpy(PasteBuff,"AT+WJAP=");
				strcat(PasteBuff,(char*) &SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_SSID_OFFSET]);
				strcat(PasteBuff,",");
				strcat(PasteBuff,(char*) &SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_SSID_PWD_OFFSET]);
				strcat(PasteBuff,"\r");
				SendAtCommand(PasteBuff);
				WifiLastDataRxB4MilliSec = 0;
				WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_RESPONSE;
				break;

			case WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_RESPONSE:
				if (WifiLastDataRxB4MilliSec > 5000) //Response Time Out
				{
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");
					}

					WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;
					WifiErrCounter++;

				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;//WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
				}
				else if (searchString((char*)WifiRxBuff, "OK") != -1) {
			        // Don't immediately query status. Wait for connection to complete.
			        WifiStatus = WIFI_STAGE_WAIT_FOR_CONNECTION;
			        WifiLastDataRxB4MilliSec = 0;
			    }
			    break;

			case WIFI_STAGE_WAIT_FOR_CONNECTION:
			    // Wait 8 seconds before checking status
				if (WifiLastDataRxB4MilliSec > 8000) //Wait Time
				    WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;
				}
				break;

			case WIFI_STAGE_NETWORK_QUERY_COMMAND:
				SendAtCommand("AT+WJAPS\r");
				WifiLastDataRxB4MilliSec = 0;
				WifiStatus = WIFI_STAGE_NETWORK_QUERY_RESPONSE;
				break;

			case WIFI_STAGE_NETWORK_QUERY_RESPONSE:
				if(WifiLastDataRxB4MilliSec > 5000) //Response Time Out
				{
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");

					}
					WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
					WifiErrCounter++;

				}
				else if(searchString((char*)WifiRxBuff,"+CIPEVENT:1,SERVER,CONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;//WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
				}
				else if (searchString((char*)WifiRxBuff, "+WJAPS:CONNECTING") != -1) {
			        // Still connecting – wait 1 second before retry
			        if (WifiLastDataRxB4MilliSec > 1000) {
			            WifiStatus = WIFI_STAGE_NETWORK_QUERY_COMMAND;
			        }
			    }
			    else if (searchString((char*)WifiRxBuff, "+WJAPS:-30") != -1) {
			        // Genuine failure – retry connection from credentials (not factory reset immediately)
			        WifiErrCounter++;
			        if (WifiErrCounter < 3) {
			            WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;
			        } else {
			            WifiStatus = WIFI_STAGE_RESET_FACTORY;  // only after 3 failures
			        }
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
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");

					}
					WifiStatus = WIFI_STAGE_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING_COMMAND;
					WifiErrCounter++;

				}
				else if(searchString((char*)WifiRxBuff,"OK") != -1)
				{
					WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
				}
				break;

			case WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND:
				MyU64Temp1.u16[0] = 0;
				MyU64Temp1.u8[0] = SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_PORT];
				MyU64Temp1.u8[1] = SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_PORT + 1];
				sprintf(PasteBuff,"AT+CIPSTART=1,tcp_client,%d.%d.%d.%d,%d\r",
						SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP],
						SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 1],
						SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 2],
						SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 3],
						MyU64Temp1.u16[0]);
				SendAtCommand(PasteBuff);
				WifiLastDataRxB4MilliSec = 0;
				WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_RESPONSE;
				break;

			case WIFI_STAGE_STATION_MODE_TCP_CLIENT_RESPONSE:
				if(WifiLastDataRxB4MilliSec > 15000) //Response Time Out
				{
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");

					}
					WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND;
					WifiErrCounter++;
				}
				else if(searchString((char*)WifiRxBuff,"SERVER,CONNECTED") != -1)
				{
					WifiStatus = WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
					WifiErrCounter = 0;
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
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");

					}
					WifiStatus = WIFI_STAGE_ENABLE_AUTO_RECEIVE_COMMAND;
					WifiErrCounter++;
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
					if(Wifi_DebugFlag == MY_TRUE)
					{	SEND_STRING_DEBUG_WITH_TS("WiFi> RTO");
					}
					WifiStatus = WIFI_STAGE_DATA_MODE_COMMAND;
					WifiErrCounter++;
				}
				else if(searchString((char*)WifiRxBuff,"OK") != -1)
				{
					WifiStatus = WIFI_STAGE_DATA_TX_RX;
					WifiDataModeFlag = MY_TRUE;
				}
				break;

			case WIFI_STAGE_DATA_TX_RX:
				if(searchString((char*)WifiRxBuff,"+CIPEVENT:SOCKET") != -1)
				{
					//if received via wifi, packet looks like this -> +CIPEVENT:SOCKET,1,9,[0,1*183]<CR><LF>
					u16Temp = searchString((char*)WifiRxBuff,"+CIPEVENT:SOCKET,1,");	//move till second comma and the the number of byte to receive

					if(u16Temp > 0)
					{
						MyU64Temp1.u16[0] = 0;
						for( ; WifiRxBuff[u16Temp] != ','; u16Temp++)
						{
							MyU64Temp1.u16[0] *= 10;
							MyU64Temp1.u16[0] += WifiRxBuff[u16Temp] - 48;
						}
						u16Temp++;	//original message is one after comma
						//activate below code to check the original message
						//if(WIFI_MASTER_DEBUG_FLAG > 0)
						//{	char *buf2 = pvPortMalloc(100*sizeof(char));
						//	sprintf (buf2, "\nWiFi Data> %s",&WifiRxBuff[u16Temp]);
						//	SEND_STRING_DEBUG_WITH_TS(buf2);
						//	vPortFree(buf2);
						//}
						ParseWifiRxPacket(&WifiRxBuff[u16Temp], MyU64Temp1.u16[0]);
					}
					else
					{
						if(Wifi_DebugFlag == MY_TRUE)
						{	char *buf1 = pvPortMalloc(50*sizeof(char));
							sprintf (buf1, "WiFi> BLANK MSG RECVED");
							SEND_STRING_DEBUG_WITH_TS(buf1);
							vPortFree(buf1);
						}
					}
				}
				else if(strlen((char*)WifiRxBuff) > 0)
				{
					if(Wifi_DebugFlag == MY_TRUE)
					{
						char *buf1 = pvPortMalloc(50*sizeof(char));
						sprintf (buf1, "WiFi> UNKNOWN RESPONSE RECVED");
						SEND_STRING_DEBUG_WITH_TS(buf1);
						vPortFree(buf1);
					}
				}
				break;
			case WIFI_STAGE_RESET_PULSE_HI:
				HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_SET);
				delayInMilliSec(2000);
				HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_RESET);

				WifiStatus = WIFI_STAGE_AT_COMMAND;
				WifiLastDataRxB4MilliSec = 0;	//delay for 100mS
				break;
			case WIFI_STAGE_RESET_PULSE_LOW:
				HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
				WifiStatus = WIFI_STAGE_AT_COMMAND;
				break;
			case WIFI_STAGE_RESET_FACTORY:
			    SendAtCommand("AT+FACTORY\r");
			    WifiLastDataRxB4MilliSec = 0;
			    WifiStatus = WIFI_STAGE_WAIT_FACTORY_RESPONSE;  // new state
			    break;

			case WIFI_STAGE_WAIT_FACTORY_RESPONSE:
			    if (searchString((char*)WifiRxBuff, "OK") != -1) {
			        // Extra reset to ensure clean state
			        SendAtCommand("AT+RST\r");
			        WifiStatus = WIFI_STAGE_WAIT_RST;
			        WifiLastDataRxB4MilliSec = 0;
			    }
			    break;

			case WIFI_STAGE_WAIT_RST:
			    if (WifiLastDataRxB4MilliSec > 2000) {
			        // After reset, query stored SSID
			        SendAtCommand("AT+WJAP?\r");
			        WifiStatus = WIFI_STAGE_CHECK_STORED_SSID;
			    }
			    break;

			case WIFI_STAGE_CHECK_STORED_SSID:
			    if (searchString((char*)WifiRxBuff, "+WJAP:") != -1) {
			        // If any SSID appears, clear it
			        SendAtCommand("AT+WJAP=\"\"\r");
			        WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;//WIFI_STAGE_CLEARED;
			    } else {
			        WifiStatus = WIFI_STAGE_WIFI_ROUTER_SSID_AND_PASSWORD_COMMAND;
			    }
			    break;
			}
			WifiRxCounter = 0;
			WifiRxBuff[WifiRxCounter] = '\0';
		}
	}
}
*/

#endif /* INC_WIFI_EMW3080_TCP_CLIENT_H_ */

