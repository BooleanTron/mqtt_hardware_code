/*
 * WiFi_EMW3080_TCP_Server.c
 *
 *  Created on: 1 Jun 2026
 *      Author: hp
 */

#include "WiFi_EMW3080.h"

#ifdef INC_WIFI_EMW3080_TCP_SERVER_H_

#include "WiFi_EMW3080_TCP_Server.h"
#include "string.h"
#include "MyDelay.h"
#include "ProjectVariable.h"
#include "ProjectMMU.h"
#include "MyFunc.h"


void wifi_TCP_Server_Operation()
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
			if(WifiErrCounter > 6)
			{	WifiStatus = WIFI_STAGE_SM_S_RESET_PULSE_HI;
				WifiErrCounter = 0;
			}
		}
		/*else if(searchString((char*)WifiRxBuff,"+WEVENT:STATION_DOWN") != -1)
		{
			WifiStatus = WIFI_STAGE_RESET_PULSE_HI ;
		}*/
		else if(searchString((char*)wifi_localBuff,"+WEVENT:STATION_UP") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_S_GET_SELF_IP ;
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
												WIFI_STAGE_SM_S_RESET_PULSE_LOW, \
												WIFI_STAGE_SM_S_RESET_PULSE_LOW,\
												WIFI_STAGE_SM_S_RESET_PULSE_LOW,\
												(WiFi_EMW3080_Sleep_Sec*1000));
		}

		/*else if(searchString((char*)wifi_localBuff,"+CIPEVENT:1,SERVER,DISCONNECTED") != -1)
		{
			WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND ;

		}
		else if(searchString((char*)wifi_localBuff,"+CIPEVENT:1,SERVER,CLOSED") != -1)
		{
			WifiStatus = WIFI_STAGE_STATION_MODE_TCP_CLIENT_COMMAND ;
		}*/

		if(WifiPrevStatus != WifiStatus)
		{
			WifiPrevStatus = WifiStatus;
		}
	}

	switch(WifiStatus){

	case WIFI_STAGE_SM_S_WAIT_RESPONSE:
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

	case WIFI_STAGE_SM_S_COMMAND_MODE:
		SendAtCommand("+++");
		ConfigureWaitForResponseParameters(\
				"OK",\
				WIFI_STAGE_SM_S_AT_COMMAND, \
				WIFI_STAGE_SM_S_AT_COMMAND,\
				WIFI_STAGE_SM_S_AT_COMMAND,\
				100);
	break;
	case WIFI_STAGE_SM_S_AT_COMMAND:	//wifi stage AT command to send
			//SendAtCommand("AT+UARTE=OFF\r");
			SendAtCommand("AT+FWVER?\r");
			ConfigureWaitForResponseParameters(	\
					"OK",\
					WIFI_STAGE_SM_S_CONNECT_ROUTER_SSID_AND_PASSWORD, \
					WIFI_STAGE_SM_S_COMMAND_MODE,\
					WIFI_STAGE_SM_S_AT_COMMAND,\
					5000);
		break;

	case WIFI_STAGE_SM_S_CONNECT_ROUTER_SSID_AND_PASSWORD:
		strcpy(PasteBuff,"AT+WJAP=");
		strcat(PasteBuff,WiFi_SSID_Name);
		strcat(PasteBuff,",");
		strcat(PasteBuff,WiFi_SSID_Password);
		strcat(PasteBuff,"\r");
		SendAtCommand(PasteBuff);
		ConfigureWaitForResponseParameters(	\
						"+WEVENT:STATION_UP",\
						WIFI_STAGE_SM_S_GET_SELF_IP, \
						WIFI_STAGE_SM_S_AT_COMMAND,\
						WIFI_STAGE_SM_S_NETWORK_QUERY,\
						10000);
		break;

	case WIFI_STAGE_SM_S_NETWORK_QUERY:
		SendAtCommand("AT+WJAPS\r");
		ConfigureWaitForResponseParameters(	\
												"+WEVENT:STATION_UP",\
												WIFI_STAGE_SM_S_GET_SELF_IP, \
												WIFI_STAGE_SM_S_CONNECT_ROUTER_SSID_AND_PASSWORD,\
												WIFI_STAGE_SM_S_NETWORK_QUERY,\
												10000);
		break;

	case WIFI_STAGE_SM_S_GET_SELF_IP:
		SendAtCommand("AT+WJAPIP?\r");
		ResponseWaitTill = HAL_GetTick() + 5000;
		WifiStatus = WIFI_STAGE_SM_S_GET_SELF_IP_RESPONSE;
		/*	below code doesn't work as its response is cleared once it matches and ip get null
		ConfigureWaitForResponseParameters(	\
												"+WJAPIP:",\
												WIFI_STAGE_SM_S_GET_SELF_IP_RESPONSE, \
												WIFI_STAGE_SM_S_NETWORK_QUERY,\
												WIFI_STAGE_SM_S_GET_SELF_IP,\
												10000);
		*/
		break;
	case WIFI_STAGE_SM_S_GET_SELF_IP_RESPONSE:
		if(ResponseWaitTill < HAL_GetTick()) //Response Time Out
		{	WifiCommandTimeOutCounter++;
			if(WifiCommandTimeOutCounter < 3)
				WifiStatus = WIFI_STAGE_SM_S_GET_SELF_IP;
			else
				WifiStatus = WIFI_STAGE_SM_S_NETWORK_QUERY;
		}
		else if(searchString((char*)wifi_localBuff,"+WJAPIP") != -1)
		{
			for(ucTemp=0 ; wifi_localBuff[ucTemp] != ':'; ucTemp++);
			ucTemp++;
			bTemp = FALSE;
			for(MyU64Temp2.c[0] = 0 ; wifi_localBuff[ucTemp] != '.'; ucTemp++)
			{	if(wifi_localBuff[ucTemp] < '0' || wifi_localBuff[ucTemp] > '9')
				{	bTemp = TRUE;
				}
				MyU64Temp2.c[0] *= 10;
				MyU64Temp2.c[0] += wifi_localBuff[ucTemp]-48;
			}
			ucTemp++;
			for(MyU64Temp2.c[1] = 0 ; wifi_localBuff[ucTemp] != '.'; ucTemp++)
			{	if(wifi_localBuff[ucTemp] < '0' || wifi_localBuff[ucTemp] > '9')
				{	bTemp = TRUE;
				}
				MyU64Temp2.c[1] *= 10;
				MyU64Temp2.c[1] += wifi_localBuff[ucTemp]-48;
			}
			ucTemp++;
			for(MyU64Temp2.c[2] = 0 ; wifi_localBuff[ucTemp] != '.'; ucTemp++)
			{	if(wifi_localBuff[ucTemp] < '0' || wifi_localBuff[ucTemp] > '9')
				{	bTemp = TRUE;
				}
				MyU64Temp2.c[2] *= 10;
				MyU64Temp2.c[2] += wifi_localBuff[ucTemp]-48;
			}
			ucTemp++;
			for(MyU64Temp2.c[3] = 0 ; wifi_localBuff[ucTemp] != ','; ucTemp++)
			{	if(wifi_localBuff[ucTemp] < '0' || wifi_localBuff[ucTemp] > '9')
				{	bTemp = TRUE;
				}
				MyU64Temp2.c[3] *= 10;
				MyU64Temp2.c[3] += wifi_localBuff[ucTemp]-48;
			}
			ucTemp++;
			if(bTemp == TRUE)
				WifiStatus = WIFI_STAGE_SM_S_GET_SELF_IP_RESPONSE;
			else
			{	if(MyU64Temp2.c[0] > 0)
					WifiStatus = WIFI_STAGE_SM_S_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING;
				else
					WifiStatus = WIFI_STAGE_SM_S_GET_SELF_IP;
				//ip
				Server.Ip[0] = MyU64Temp2.c[0];	//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP]     = MyU64Temp2.u8[0];
				Server.Ip[1] = MyU64Temp2.c[1];	//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 1] = MyU64Temp2.u8[1];
				Server.Ip[2] = MyU64Temp2.c[2];	//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 2] = MyU64Temp2.u8[2];
				Server.Ip[3] = MyU64Temp2.c[3];	//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_IP + 3] = MyU64Temp2.u8[3];
				//port
				Server.Port = MyU64Temp1.i[0] = 10001;
				//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_PORT]     = MyU64Temp1.u8[0];
				//SettingBuffer[HLC_WIFI_START_ADDRESS + WIFI_TABLE_OFFSET + WIFI_TABLE_RECORD_SIZE * 0 + WIFI_FIELD_DESTINATION_PORT + 1] = MyU64Temp1.u8[1];

			}
		}
		break;
	case WIFI_STAGE_SM_S_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING:
		SendAtCommand("AT+CIPSTOP=0\r");
		ConfigureWaitForResponseParameters(	\
												"OK",\
												WIFI_STAGE_SM_S_START_TCP_SERVER, \
												WIFI_STAGE_SM_S_GET_SELF_IP,\
												WIFI_STAGE_SM_S_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING,\
												10000);
		break;

	case WIFI_STAGE_SM_S_START_TCP_SERVER:
		SendAtCommand("AT+CIPSTART=0,tcp_server,10001\r");
		ConfigureWaitForResponseParameters(	\
						"OK",\
						WIFI_STAGE_SM_S_ENABLE_AUTO_RECEIVE, \
						WIFI_STAGE_SM_S_DISCONNECT_ALL_CONNECTION_BEFORE_MAKING,\
						WIFI_STAGE_SM_S_START_TCP_SERVER,\
						10000);
		break;

	case WIFI_STAGE_SM_S_ENABLE_AUTO_RECEIVE:
		SendAtCommand("AT+CIPRECVCFG=1\r");
		ConfigureWaitForResponseParameters(	\
										"OK",\
										WIFI_STAGE_SM_S_DATA_MODE, \
										WIFI_STAGE_SM_S_START_TCP_SERVER,\
										WIFI_STAGE_SM_S_ENABLE_AUTO_RECEIVE,\
										10000);
		break;

	case WIFI_STAGE_SM_S_DATA_MODE:
		SendAtCommand("AT+CIPSENDRAW\r");
		ConfigureWaitForResponseParameters(	\
										"OK",\
										WIFI_STAGE_SM_S_DATA_TX_RX, \
										WIFI_STAGE_SM_S_ENABLE_AUTO_RECEIVE,\
										WIFI_STAGE_SM_S_DATA_MODE,\
										10000);
		break;

	case WIFI_STAGE_SM_S_DATA_TX_RX:
		if(searchString((char*)wifi_localBuff,"+CIPEVENT:CLIENT,CLOSED,") != -1)
		{
			//do nothing. Client has closed the connection. it will connect whenever required.
		}
		else if(searchString((char*)wifi_localBuff,"+CIPEVENT:CLIENT,CONNECTED,") != -1)
		{
			//do nothing. Client has the connection. now there will be data transfer
		}
		else if(searchString((char*)wifi_localBuff,"+WEVENT:STATION_DOWN") != -1)
		{
			WifiStatus = WIFI_STAGE_SM_S_CONNECT_ROUTER_SSID_AND_PASSWORD;
		}
		else if(searchString((char*)wifi_localBuff,"+CIPEVENT:SOCKET") != -1)
		{
			//if received via wifi, packet looks like this -> +CIPEVENT:SOCKET,1,9,[0,1*183]<CR><LF>
			//                                                +CIPEVENT:SOCKET,0,50645,11,server test<CR><LF>

			u16Temp = searchString((char*)wifi_localBuff,"+CIPEVENT:SOCKET,0,");	//move till second comma and the the number of byte to receive
			//move till next comma to get the number of char received
			for( ; wifi_localBuff[u16Temp] != ','; u16Temp++);
			u16Temp++;	//original message is one after comma

			if(u16Temp > 0)
			{
				MyU64Temp1.i[0] = 0;
				for( ; wifi_localBuff[u16Temp] != ','; u16Temp++)
				{
					MyU64Temp1.i[0] *= 10;
					MyU64Temp1.i[0] += wifi_localBuff[u16Temp] - 48;
				}
				u16Temp++;	//original message is one after comma
				/*
				if(WIFI_MASTER_DEBUG_FLAG > 0)
				{	char *buf2 = pvPortMalloc(100*sizeof(char));
					sprintf (buf2, "\nWiFi Data> %s",&WifiRxBuff[u16Temp]);
					SEND_STRING_DEBUG_WITH_TS(buf2);
					vPortFree(buf2);
				}*/
				ParseWifiRxPacket(&wifi_localBuff[u16Temp], MyU64Temp1.i[0]);

			}
			else
			{
				
			}
		}
		else if(strlen((char*)wifi_localBuff) > 0)
		{
			
		}
		break;
	case WIFI_STAGE_SM_S_RESET_PULSE_HI:
		//HAL_GPIO_WritePin(CTS61B_RST_GPIO_Port, CTS61B_RST_Pin, GPIO_PIN_SET);
		ConfigureWaitForResponseParameters(	\
											"OK",\
											WIFI_STAGE_SM_S_RESET_PULSE_LOW, \
											WIFI_STAGE_SM_S_RESET_PULSE_LOW,\
											WIFI_STAGE_SM_S_RESET_PULSE_LOW,\
											2000);
	break;

	case WIFI_STAGE_SM_S_RESET_PULSE_LOW:
		//HAL_GPIO_WritePin(GPIOD, GPIO_PIN_4, GPIO_PIN_RESET);
		ConfigureWaitForResponseParameters(	\
											"OK",\
											WIFI_STAGE_SM_S_AT_COMMAND, \
											WIFI_STAGE_SM_S_AT_COMMAND,\
											WIFI_STAGE_SM_S_AT_COMMAND,\
											2000);
		//2000mS is for waiting module to boot
		break;

	case WIFI_STAGE_SM_S_RESET_FACTORY:
			SendAtCommand("AT+FACTORY\r");
			ConfigureWaitForResponseParameters(	\
										"OK",\
										WIFI_STAGE_SM_S_CHECK_STORED_SSID, \
										WIFI_STAGE_SM_S_COMMAND_MODE,\
										WIFI_STAGE_SM_S_RESET_FACTORY,\
										10000);
		break;

	case WIFI_STAGE_SM_S_CHECK_STORED_SSID:
		SendAtCommand("AT+WJAP?\r");
		ConfigureWaitForResponseParameters(	\
														"+WJAP:",\
														WIFI_STAGE_SM_S_CONNECT_ROUTER_SSID_AND_PASSWORD, \
														WIFI_STAGE_SM_S_COMMAND_MODE,\
														WIFI_STAGE_SM_S_CHECK_STORED_SSID,\
														10000);
		// If any SSID appears, clear it
		break;
	}
}


#endif /* INC_WIFI_EMW3080_TCP_SERVER_H_ */


