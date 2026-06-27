/*
 * MyMqtt_WiFi_EMW3080.c
 *
 *  Created on: 6 Jun 2026
 *      Author: hp
 */

#/*
 * MyMqtt_WiFi_EMW3080.c
 *
 * Non-blocking MQTT client for EMW3080 (command mode, using AT+CIPSEND)
 */
#include "WiFi_EMW3080.h" // For SendPacketWifi and your receive function

 #ifdef WIFI_CLIENT_MQTT

#include "MyMqtt_WiFi_EMW3080.h"
#include "MQTTPacket.h"
#include "MQTTConnect.h"
#include "MQTTPublish.h"
#include "MQTTSubscribe.h"
#include "ProjectConstants.h"
#include <stdio.h>
#include <string.h>
#include "MyFunc.h"



MQTT_State_t mqtt_state = MQTT_STATE_IDLE;

bool publish_flag = false;		//Flag to be set true once data to be publish is available.

// Buffers for outgoing MQTT packets (serialized)
static unsigned char mqtt_send_buffer[256];
static uint16_t mqtt_send_len;

// Incoming MQTT packet (from +CIPEVENT:SOCKET)
uint8_t  mqtt_rx_buf[512];
uint16_t mqtt_rx_len = 0;
bool     mqtt_rx_ready = false;

// Non‑blocking wait state
static char     mqtt_wait_for_str[32];
static uint32_t mqtt_wait_timeout_ms;
static uint32_t mqtt_wait_start;
static bool     mqtt_waiting = false;

// MQTT packet ID counter
static uint16_t next_packet_id = 1;

// ======================== Forward declarations ========================
static void process_mqtt_incoming(uint8_t* data, uint16_t len);
static void mqtt_send_packet_start(uint16_t len);   // sends AT+CIPSEND=1,<len>
static void on_mqtt_wait_success(void);
static void on_mqtt_wait_timeout(void);

// ======================== Public API ========================
void WiFi_Mqtt_Operation(void) {
	static MQTT_State_t mqtt_prev_state = MQTT_STATE_OVER;
	static uint32_t mqtt_last_ping_time = 0;
	static uint32_t mqtt_last_heart_beat_time = 0;
	
	if(mqtt_prev_state != mqtt_state)
	{
		mqtt_prev_state = mqtt_state;
	}

	// 1. Handle incoming MQTT packet (from +CIPEVENT:SOCKET)
	if (mqtt_rx_ready) {
			process_mqtt_incoming(mqtt_rx_buf, mqtt_rx_len);
			mqtt_rx_ready = false;
			mqtt_rx_len = 0;
	}

	// 2. Handle ongoing wait for a string (">", "OK", ...)
	if (mqtt_waiting) {
			if (searchString((char*)wifi_localBuff, mqtt_wait_for_str) != -1) {
					mqtt_waiting = false;
					on_mqtt_wait_success();
			} else if ((HAL_GetTick() - mqtt_wait_start) > mqtt_wait_timeout_ms) {
					mqtt_waiting = false;
					on_mqtt_wait_timeout();
			}
			return; // Do not advance state machine until wait completes
	}

	// 3. State machine
	switch (mqtt_state) {
			case MQTT_STATE_IDLE:
				// When you begin a new connection, set last_ping to 0 so that it gets current tick at state MQTT_STATE_RUN
				mqtt_last_ping_time = 0;
				
				mqtt_state = MQTT_STATE_SEND_CONNECT_WAIT_PROMPT;
					// Build CONNECT packet
					{
							MQTTPacket_connectData connectData = MQTTPacket_connectData_initializer;
							connectData.MQTTVersion = 4;
							/* VASU SERVER SETTING STARTS*
							static char clientID[17];
							snprintf(clientID, sizeof(clientID), "%ld", SerialNo); // adjust format for your type
							connectData.clientID.cstring = clientID;
							connectData.username.cstring = "CORE_HUB";//"P0AozHmXcgz5u05dFZBI";	//your_broker_username
							connectData.password.cstring = "cts@1980";	//your_broker_password
							/* VASU SERVER SETTING ENDS*/
						
							/*ARUN SERVER SETTING STARTS */
							connectData.clientID.cstring = "STM32_EMW3080_23102026";
							connectData.username.cstring = "stm32";//"P0AozHmXcgz5u05dFZBI";	//your_broker_username
							connectData.password.cstring = "STM32@";	//your_broker_password
							/*ARUN SERVER SETTING ENDS */
							
							connectData.keepAliveInterval = KEEP_ALIVE_INTERVAL_SEC;
							connectData.cleansession = 1;
							mqtt_send_len = MQTTSerialize_connect(mqtt_send_buffer, sizeof(mqtt_send_buffer), &connectData);
							if (mqtt_send_len <= 0) {
									mqtt_state = MQTT_STATE_ERROR;
							}
					}
					break;

			case MQTT_STATE_SEND_CONNECT_WAIT_PROMPT:
					mqtt_send_packet_start(mqtt_send_len);
					break;

			case MQTT_STATE_SEND_CONNECT_DATA:
					SendPacketWifi((char*)mqtt_send_buffer, mqtt_send_len);
					// Now wait for "OK"
					strcpy(mqtt_wait_for_str, "OK");
					mqtt_wait_timeout_ms = 3000;
					mqtt_waiting = true;
					mqtt_wait_start = HAL_GetTick();
					mqtt_state = MQTT_STATE_SEND_CONNECT_WAIT_OK;
					break;

			case MQTT_STATE_SEND_CONNECT_WAIT_OK:
					// Waiting for "OK" – handled by callback on_mqtt_wait_success
					break;

			case MQTT_STATE_WAIT_CONNACK:
					// Incoming packet will be processed in process_mqtt_incoming
					break;

			case MQTT_STATE_SEND_SUBSCRIBE_WAIT_PROMPT:
			case MQTT_STATE_SEND_PUBLISH_WAIT_PROMPT:
					mqtt_send_packet_start(mqtt_send_len);
					break;

			case MQTT_STATE_SEND_SUBSCRIBE_DATA:
					SendPacketWifi((char*)mqtt_send_buffer, mqtt_send_len);
					strcpy(mqtt_wait_for_str, "OK");	 // Now wait for "OK"
					mqtt_wait_timeout_ms = 3000;
					mqtt_waiting = true;
					mqtt_wait_start = HAL_GetTick();
					mqtt_state = MQTT_STATE_SEND_SUBSCRIBE_WAIT_OK;
					break;

			case MQTT_STATE_SEND_PUBLISH_DATA:
				SendPacketWifi((char*)mqtt_send_buffer, mqtt_send_len);
				strcpy(mqtt_wait_for_str, "OK");	 // Now wait for "OK"
				mqtt_wait_timeout_ms = 3000;
				mqtt_waiting = true;
				mqtt_wait_start = HAL_GetTick();
				mqtt_state = MQTT_STATE_SEND_PUBLISH_WAIT_OK;
				break;

			case MQTT_STATE_SEND_SUBSCRIBE_WAIT_OK:
				// Waiting for "OK" – handled by callback on_mqtt_wait_success
				break;

			case MQTT_STATE_SEND_PUBLISH_WAIT_OK:
					// Waiting for "OK" – handled by callback on_mqtt_wait_success
					break;

			case MQTT_STATE_WAIT_SUBACK:
				//handled by process_mqtt_incoming
					break;

			case MQTT_STATE_RUN:
				// Here you can check for publish requests, etc.
				if ((HAL_GetTick() - mqtt_last_heart_beat_time) >= STATUS_REPORT_INTERVAL_MS) {
					char topic_str[50];
					sprintf(topic_str,"dev/%ld/status",SerialNo);//heart beat topic with current status
					//const char* topic_str = "devices/65793/status";	//heart beat topic with current status

					MQTTString topic = MQTTString_initializer;
					topic.cstring = (char*)topic_str;
					const char* payload = "online";
					mqtt_send_len = MQTTSerialize_publish ( mqtt_send_buffer,
															sizeof(mqtt_send_buffer),
															0,
															0,	//QoS
															0,
															0,
															topic,
															(unsigned char*)payload,
															strlen(payload));
					if (mqtt_send_len > 0) {
						mqtt_state = MQTT_STATE_SEND_PUBLISH_WAIT_PROMPT;
						mqtt_last_heart_beat_time = HAL_GetTick();
					}
				}
				
				// Example: publish a message once (use a flag to send only once)
				if (publish_flag) {
					//const char* topic_str = "test/topic";	//your topic
					char* topic_str = "devices/65793/status";	//your topic

					MQTTString topic = MQTTString_initializer;
					topic.cstring = (char*)topic_str;
					const char* payload = "online";
					mqtt_send_len = MQTTSerialize_publish ( mqtt_send_buffer,
															sizeof(mqtt_send_buffer),
															0,
															0,	//QoS
															0,
															0,
															topic,
															(unsigned char*)payload,
															strlen(payload));
					if (mqtt_send_len > 0) {
						mqtt_state = MQTT_STATE_SEND_PUBLISH_WAIT_PROMPT;
						publish_flag = false;
					}
				}

				//keep alive pinging
				// Initialize timers on first entry after a fresh start
				if (mqtt_last_ping_time == 0) {
					mqtt_last_ping_time = HAL_GetTick();
					//mqtt_last_publish_time = HAL_GetTick();
				}
				// Send PINGREQ every 60 seconds (less than keep-alive 120s)
				if ((HAL_GetTick() - mqtt_last_ping_time) >= PING_INTERVAL_MS) {
					// Serialize PINGREQ (no payload)
					mqtt_send_len = MQTTSerialize_pingreq(mqtt_send_buffer, sizeof(mqtt_send_buffer));
					if (mqtt_send_len > 0) {
						mqtt_state = MQTT_STATE_SEND_PINGREQ_WAIT_PROMPT;
						mqtt_last_ping_time = HAL_GetTick();
					}
				}
				break;

			case MQTT_STATE_ERROR:
					// Reset MQTT state and possibly request TCP reconnection
					mqtt_state = MQTT_STATE_IDLE;
					break;

			//keep connection live cases STARTS
			case MQTT_STATE_SEND_PINGREQ_WAIT_PROMPT:
					mqtt_send_packet_start(mqtt_send_len);
					break;

			case MQTT_STATE_SEND_PINGREQ_DATA:
					SendPacketWifi((char*)mqtt_send_buffer, mqtt_send_len);
					strcpy(mqtt_wait_for_str, "OK");
					mqtt_wait_timeout_ms = 3000;
					mqtt_waiting = true;
					mqtt_wait_start = HAL_GetTick();
					mqtt_state = MQTT_STATE_SEND_PINGREQ_WAIT_OK;
					break;

			case MQTT_STATE_SEND_PINGREQ_WAIT_OK:
					// Waiting for OK – handled by callback
					break;
			//keep connection live cases ENDS

			default:
					break;
	}
}

// Called when we need to start sending a packet: send "AT+CIPSEND=1,<len>\r"
static void mqtt_send_packet_start(uint16_t len) {
    char cmd[32];
    snprintf(cmd, sizeof(cmd), "AT+CIPSEND=1,%d\r", len);
    SendStringWifi(cmd);
    strcpy(mqtt_wait_for_str, ">");
    mqtt_wait_timeout_ms = 500;
    mqtt_waiting = true;
    mqtt_wait_start = HAL_GetTick();
    // Next state will be set by on_mqtt_wait_success according to current state
}

// Callback when expected string (">", "OK") is received
static void on_mqtt_wait_success(void) {
    switch (mqtt_state) {
        case MQTT_STATE_SEND_CONNECT_WAIT_PROMPT:
            mqtt_state = MQTT_STATE_SEND_CONNECT_DATA;
            break;
        case MQTT_STATE_SEND_CONNECT_WAIT_OK:
            mqtt_state = MQTT_STATE_WAIT_CONNACK;
            break;
        case MQTT_STATE_SEND_SUBSCRIBE_WAIT_PROMPT:
            mqtt_state = MQTT_STATE_SEND_SUBSCRIBE_DATA;
            break;
        case MQTT_STATE_SEND_SUBSCRIBE_WAIT_OK:
            mqtt_state = MQTT_STATE_WAIT_SUBACK;
            break;
        case MQTT_STATE_SEND_PUBLISH_WAIT_PROMPT:
            mqtt_state = MQTT_STATE_SEND_PUBLISH_DATA;
            break;
        case MQTT_STATE_SEND_PUBLISH_WAIT_OK:
            mqtt_state = MQTT_STATE_RUN;   // publish complete, go back to RUN state
            break;

        //keep connection live cases STARTS
        case MQTT_STATE_SEND_PINGREQ_WAIT_PROMPT:
            mqtt_state = MQTT_STATE_SEND_PINGREQ_DATA;
            break;
        case MQTT_STATE_SEND_PINGREQ_WAIT_OK:
            mqtt_state = MQTT_STATE_RUN;
            break;
        //keep connection live cases ENDS

        default:
            break;
    }
}

// Callback on timeout
static void on_mqtt_wait_timeout(void) {
    // Timeout while waiting for prompt or OK – go to error state
    mqtt_state = MQTT_STATE_ERROR;
}

// Process an incoming MQTT packet (extracted from +CIPEVENT:SOCKET)
static void process_mqtt_incoming(uint8_t* data, uint16_t len) {
	// At the beginning of process_mqtt_incoming
	if (data[0] == 0xD0) {
	    // PINGRESP received, nothing to do
	    return;
	}

	switch (mqtt_state) {
    // CONNACK is 4 bytes: 0x20, 0x02, sessionPresent, returnCode
    case MQTT_STATE_WAIT_CONNACK:
        if (len >= 4 && data[0] == 0x20 && data[1] == 0x02) {
            uint8_t returnCode = data[3];
            if (returnCode == 0) {
                // Connection accepted – prepare SUBSCRIBE packet
								char topic_str[50];
								snprintf(topic_str,sizeof(topic_str), "devices/%ld/#",SerialNo);//heart beat topic
                //const char* topic_str = "devices/12345678/#";	//your topic
								//const char* topic_str = "hub_id/#";	//your topic	this works with arun server
								int qos = 0;
                MQTTString topic = MQTTString_initializer;
                topic.cstring = (char*)topic_str;
                mqtt_send_len = MQTTSerialize_subscribe(mqtt_send_buffer, sizeof(mqtt_send_buffer),
                                                          0, next_packet_id++, 1, &topic, &qos);
                if (mqtt_send_len > 0) {
                    mqtt_state = MQTT_STATE_SEND_SUBSCRIBE_WAIT_PROMPT;
                } else {
                    mqtt_state = MQTT_STATE_ERROR;
                }
            } else {
                mqtt_state = MQTT_STATE_ERROR;
            }
        } else {
            mqtt_state = MQTT_STATE_ERROR;
        }
        break;

    case MQTT_STATE_WAIT_SUBACK:
        {
            unsigned short packet_id;
            int count = 1;               // int, not unsigned char
            int granted_qos[1];          // array of int, not unsigned char
            if (MQTTDeserialize_suback(&packet_id, 1, &count, granted_qos, data, len) == 1) {
                // Subscription successful
                mqtt_state = MQTT_STATE_RUN;
            } else {
                mqtt_state = MQTT_STATE_ERROR;
            }
        }
        break;
	default:
		// Other packets (e.g., incoming PUBLISH) can be handled here
		if (data[0] == 0x30) { // PUBLISH
			// Deserialize or manually parse the topic and payload
			/*if(Wifi_DebugFlag == MY_TRUE) {
				// For now, just print the raw bytes
				SEND_STRING_DEBUG_WITH_TS("PUBLISH received");
				// If you don't know the offset, just print the entire data buffer:
				sendPacketDebug("PUBLISH data: ", (char*)data, len);
			}*/
			//extract payload from the publish data
			//sendPacketDebug("Payload: ", (char*)(data+??), len-??);
			WifiLastServerRxB4Sec = 0;
			HAL_Delay(1);	//for breakpoint during debugging
		}
		break;
    }
}

// Function to be called from your DATA_TX_RX state when a +CIPEVENT:SOCKET arrives
// It sets the receive buffer and flag.
void mqtt_set_rx_data(uint8_t* data, uint16_t len) {
    if (len < sizeof(mqtt_rx_buf)) {
        memcpy(mqtt_rx_buf, data, len);
        mqtt_rx_len = len;
        mqtt_rx_ready = true;
    }
}
#endif
