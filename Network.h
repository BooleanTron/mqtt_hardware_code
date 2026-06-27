/*
 * MQTT_Network.h
 *
 *  Created on: 5 Jun 2026
 *      Author: hp
 */

#ifndef SRC_MQTT_NETWORK_H_
#define SRC_MQTT_NETWORK_H_

typedef struct Network {
    int (*mqttread)(struct Network*, unsigned char*, int, int);
    int (*mqttwrite)(struct Network*, unsigned char*, int, int);
    void (*disconnect)(struct Network*);
    // You can add your own members here if needed, e.g., a socket or connection handle
} Network;

void NetworkInit(Network*);

#endif /* SRC_MQTT_NETWORK_H_ */
