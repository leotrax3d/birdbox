/*
 * netmgr.h - WLAN-Verwaltung: Station mit automatischem Hotspot-Fallback,
 *            Captive Portal, mDNS und Zeitsynchronisation.
 *
 * Ablauf:
 *   1. Ist eine SSID gespeichert -> als Station verbinden.
 *   2. Klappt das nicht -> AP_STA: Hotspot geht auf, Station versucht es
 *      im Hintergrund weiter. Das Dashboard ist dabei durchgehend erreichbar.
 *   3. Sobald die Station steht -> Hotspot nach einer Schonfrist abschalten.
 */
#pragma once

#include <Arduino.h>

void   netBegin();
void   netLoop();

bool   netApActive();
bool   netStaConnected();
String netIpString();          // bevorzugt die Station-Adresse
String netApIpString();
int    netRssi();
String netStatusText();

// Neue Zugangsdaten uebernehmen und sofort testen.
// Gibt true zurueck, wenn die Verbindung innerhalb von timeoutMs steht.
bool   netTryConnect(const String &ssid, const String &pass, uint32_t timeoutMs = 15000);
void   netForceAp();           // Hotspot manuell aktivieren

// WLAN-Suche (asynchron)
void   netScanStart();
String netScanResultJson();

// Zeit
bool   timeIsValid();
String timeString();           // "HH:MM:SS" oder "--:--:--"
int    minutesOfDay();         // -1 wenn keine gueltige Zeit

// Tagesplan: liefert die Lautstaerke des gerade gueltigen Zeitfensters.
// -1 = kein Plan aktiv (Grundlautstaerke benutzen), 0 = stumm, sonst 1..21.
int    scheduledVolume();
int    activeSlot();           // -1 wenn keiner greift
bool   isQuietTime();          // true = gerade stumm laut Plan
