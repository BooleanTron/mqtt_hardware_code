/*
 * MQTT_Timer.h
 *
 *  Created on: 5 Jun 2026
 *      Author: hp
 */

#ifndef SRC_MQTT_MQTT_TIMER_H_
#define SRC_MQTT_MQTT_TIMER_H_

#include <stdint.h>

typedef struct MQTT_Timer {
    uint32_t start_time;
    uint32_t timeout_ms;
} MQTT_Timer;

void TimerInit(MQTT_Timer*);
char TimerIsExpired(MQTT_Timer*);
void TimerCountdownMS(MQTT_Timer*, unsigned int);
void TimerCountdown(MQTT_Timer*, unsigned int);
int TimerLeftMS(MQTT_Timer*);


#endif /* SRC_MQTT_MQTT_TIMER_H_ */
