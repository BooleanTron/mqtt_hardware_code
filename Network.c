/*
 * MQTT_Network.c
 *
 *  Created on: 5 Jun 2026
 *      Author: hp
 */
#include "WiFi_EMW3080.h" // For SendPacketWifi and your receive function
 
#ifdef WIFI_CLIENT_MQTT

#include <Network.h>
#include "string.h"
#include "WiFI_EMW3080_TCP_Client.h"

// --- Implement these two functions based on your existing code ---
static int emw3080_send(unsigned char* buf, int len) {
    // Calls your existing function to send data to the EMW3080 module.
    // Ensure SendPacketWifi handles the raw buffer correctly.
	  SendPacketWifi((char*)buf, len);
    return len; // Return number of bytes sent, or -1 on error
}
static int emw3080_recv(unsigned char* buf, int len, int timeout_ms) {
    int bytes;
		uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms) {
        bytes = wifi_read_rx_buffer(buf, len);
        if (bytes > 0) {
            
            return bytes;
        }
        HAL_Delay(1);
    }
    return -1; // Timeout
}
/*
static int emw3080_recv(unsigned char* buf, int len, int timeout_ms) {
    // TODO: Retrieve data from the EMW3080's response buffer (WifiRxBuff).
    // This function should wait up to 'timeout_ms' milliseconds for data to arrive.
    // The exact implementation depends on how you handle incoming data from the EMW3080.
    // You may need to use a queue or a flag set in your UART ISR.

    // --- Placeholder implementation ---
    // Replace this with your actual logic to copy available data from WifiRxBuff.
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < timeout_ms) {
        if (MQTT_DataReceiveFlag == MY_TRUE) {	// Condition: new socket data is available in WifiRxBuff
            // Copy the data from your global buffer into 'buf'
        	int bytes_copied = (len < MQTT_DataReceiveLength) ? len : MQTT_DataReceiveLength;
			memcpy(buf, MQTT_RxBuff, bytes_copied); // Use a dedicated MQTT buffer
			// Clear flag and reset length
			MQTT_DataReceiveFlag = MY_FALSE;
			MQTT_DataReceiveLength = 0;
			return bytes_copied;
        }
        // Optional: Add a small delay to avoid busy-looping
        HAL_Delay(1);
    }
    return -1; // Timeout
}*/
// ----------------------------------------------------------------

static int mqtt_network_read(Network* n, unsigned char* buffer, int len, int timeout_ms) {
    return emw3080_recv(buffer, len, timeout_ms);
}

static int mqtt_network_write(Network* n, unsigned char* buffer, int len, int timeout_ms) {
    return emw3080_send(buffer, len);
}

void NetworkInit(Network* n) {
    n->mqttread = mqtt_network_read;
    n->mqttwrite = mqtt_network_write;
    n->disconnect = NULL;
}
#endif
