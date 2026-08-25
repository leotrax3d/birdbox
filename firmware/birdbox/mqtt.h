/*
 * mqtt.h - Minimaler MQTT-3.1.1-Client fuer Home Assistant.
 *
 * Deckt genau das ab, was gebraucht wird: CONNECT mit optionalem Login und
 * Last Will, PUBLISH und SUBSCRIBE mit QoS 0, Keepalive per PINGREQ.
 * Kein TLS, keine Sitzungswiederaufnahme - beides braucht eine Box im
 * Heimnetz nicht, spart aber eine Fremdbibliothek.
 *
 * Topics (Basis frei einstellbar, Standard "birdbox"):
 *   <basis>/status   online | offline          (retained, Last Will)
 *   <basis>/state    JSON mit Praesenz, Lautstaerke, laufendem Sound
 *   <basis>/cmd      Kommandos, siehe mqttHandleCommand()
 */
#pragma once

#include <Arduino.h>

void        mqttBegin();
void        mqttLoop();
void        mqttStop();

bool        mqttConnected();
const char *mqttStatusText();

// Zustand veroeffentlichen. force = auch dann senden, wenn sich nichts
// geaendert hat (z. B. direkt nach dem Verbinden).
void        mqttPublishState(bool force = false);

// --- Duett zwischen zwei Boxen ---
// Der eigene Ruf wird auf dem gemeinsamen Topic gemeldet; die andere Box
// antwortet darauf. mqttDuetDue() meldet aus loop() heraus, wann die eigene
// Antwort faellig ist, und liefert den Namen der rufenden Box.
void        mqttPublishDuet();

// Ereignis fuer die Geraete-Ausloeser in Home Assistant. Erlaubte Namen:
// presence_on, presence_off, play_start, play_end, duet_reply.
void        mqttPublishEvent(const char *name);
bool        mqttDuetDue(String &from);
