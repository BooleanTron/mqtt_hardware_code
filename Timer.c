/*
 * MQTT_Timer.c
 *
 *  Created on: 5 Jun 2026
 *      Author: hp
 */
#include "Timer.h"
#include "main.h" // Or whichever header contains HAL_GetTick()

void TimerInit(MQTT_Timer* t) {
    t->start_time = 0;
    t->timeout_ms = 0;
}

char TimerIsExpired(MQTT_Timer* t) {
    return (HAL_GetTick() - t->start_time) >= t->timeout_ms;
}

void TimerCountdownMS(MQTT_Timer* t, unsigned int timeout) {
    t->start_time = HAL_GetTick();
    t->timeout_ms = timeout;
}

void TimerCountdown(MQTT_Timer* t, unsigned int timeout) {
    TimerCountdownMS(t, timeout * 1000);
}

int TimerLeftMS(MQTT_Timer* t) {
    int remaining = t->timeout_ms - (HAL_GetTick() - t->start_time);
    return (remaining > 0) ? remaining : 0;
}

