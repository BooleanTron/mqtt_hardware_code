/*
 * MyMqtt_WiFi_EMW3080.h
 *
 *  Created on: 6 Jun 2026
 *      Author: hp
 */

#ifndef SRC_MQTT_MYMQTT_WIFI_EMW3080_H_
#define SRC_MQTT_MYMQTT_WIFI_EMW3080_H_

#include <stdint.h>
#include <stdbool.h>

#define PING_INTERVAL_MS 					60000
#define KEEP_ALIVE_INTERVAL_SEC		120
#define STATUS_REPORT_INTERVAL_MS	30000	//30 SEC

// ======================== MQTT State Machine ========================
typedef enum {
    MQTT_STATE_IDLE = 0,
    MQTT_STATE_SEND_CONNECT_WAIT_PROMPT,
    MQTT_STATE_SEND_CONNECT_DATA,
    MQTT_STATE_SEND_CONNECT_WAIT_OK,
    MQTT_STATE_WAIT_CONNACK,
    MQTT_STATE_SEND_SUBSCRIBE_WAIT_PROMPT,
    MQTT_STATE_SEND_SUBSCRIBE_DATA,
    MQTT_STATE_SEND_SUBSCRIBE_WAIT_OK,
    MQTT_STATE_WAIT_SUBACK,
    MQTT_STATE_RUN,
    MQTT_STATE_SEND_PUBLISH_WAIT_PROMPT,
    MQTT_STATE_SEND_PUBLISH_DATA,
    MQTT_STATE_SEND_PUBLISH_WAIT_OK,
    MQTT_STATE_WAIT_PUBACK,
    MQTT_STATE_ERROR,
	MQTT_STATE_SEND_PINGREQ_WAIT_PROMPT,
	MQTT_STATE_SEND_PINGREQ_DATA,
	MQTT_STATE_SEND_PINGREQ_WAIT_OK,
	
	MQTT_STATE_OVER,
} MQTT_State_t;

extern MQTT_State_t mqtt_state;

extern uint8_t  mqtt_rx_buf[512];
extern uint16_t mqtt_rx_len;
extern bool		mqtt_rx_ready;

extern void WiFi_Mqtt_Operation(void);

#endif /* SRC_MQTT_MYMQTT_WIFI_EMW3080_H_ */
