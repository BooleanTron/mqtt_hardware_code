#include "ProjectConstants.h"

#if ( WIFI_PRESENT_ABSENT == WIFI_PRESENT)

#ifndef __WIFI_EMW3080_H__
#define __WIFI_EMW3080_H__

#include<stm32f0xx_hal.h>
#include "main.h"

extern UART_HandleTypeDef huart1;
#define WIFI_UART &huart1

#define WIFI_MODE_TCP_CLIENT 0
#define WIFI_MODE_TCP_SERVER 1
#define WIFI_MODE	WIFI_MODE_TCP_CLIENT

#if (WIFI_MODE == WIFI_MODE_TCP_CLIENT)
	#define INC_WIFI_EMW3080_TCP_CLIENT_H_
	#define WIFI_CLIENT_MQTT
#endif
#if (WIFI_MODE == WIFI_MODE_TCP_SERVER)
	#define INC_WIFI_EMW3080_TCP_SERVER_H_
#endif

#define WIFI_RX_BUFF_SIZE 300

struct ip_port
{	uint8_t Ip[4];
	uint16_t Port;
};
extern struct ip_port Server;
//extern uint8_t WifiRxBuff[WIFI_RX_BUFF_SIZE];
extern uint8_t wifi_localBuff[WIFI_RX_BUFF_SIZE];
//extern uint16_t WifiRxCounter;
extern uint16_t bytes_available;

extern uint8_t WifiStatus;
extern uint8_t WifiErrCounter;
extern uint8_t WifiCommandTimeOutCounter;
extern uint16_t WiFi_EMW3080_Sleep_Sec;
extern uint16_t WifiLastDataRxB4MilliSec;
extern char WiFi_SSID_Name[33];
extern char WiFi_SSID_Password[33];

extern char expectedResponse[32];  // String we are waiting for (e.g., "OK", "ERROR", "+WEVENT:STATION_UP")
extern uint8_t nextStateOnSuccess;  // State to go to when expected response is found
extern uint8_t nextStateOnFail;		// State to go to when response is other than expected.
extern uint8_t nextStateOnTimeOut;  // State to go to on timeout (optional, can reuse same as retry)
extern uint32_t ResponseWaitTill;      // Timeout in milliseconds

//variable not required for main application
extern uint16_t WifiLastServerRxB4Sec;	//last server connection before x sec

extern void ParseWifiRxPacket(uint8_t* dataPtr, uint16_t len);
extern void SendStringWifi (char *string);
extern void SendPacketWifi(char* buff, uint16_t len);
extern void WifiRxISR(void);
//extern void ParseWifiRxPacket(uint8_t* dataPtr, uint16_t len);
extern void WiFiOperation(void);
extern void SendAtCommand(char* command);
extern void MX_WIFI_UART_Init(void);
extern void ConfigureWaitForResponseParameters(const char* expected, uint8_t StateOnSuccess, uint8_t StateOnFail, uint8_t StateOnTimeOut, uint32_t timeoutMs);

extern uint16_t wifi_get_rx_counter(void);						// Read the current counter (atomic read with interrupt disable)
extern int wifi_read_rx_buffer(uint8_t *dest, int max_len);		// Copy data from the buffer into a user buffer, and remove it
extern void wifi_clear_rx_buffer(void);							// Clear the buffer (optional)

#endif
#endif
