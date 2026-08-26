/*
 * web_api.h - HTTP-Dashboard, JSON-API, Datei-Upload und OTA.
 */
#pragma once

#include <Arduino.h>

void webBegin();
void webLoop();

// Nur HTTP bedienen, ohne Neustart-Logik. Fuer lange Schleifen, die loop()
// blockieren - derzeit der Firmware-Download.
void webPump();

// Wird vom Webserver gesetzt und in loop() ausgefuehrt, damit der Neustart
// nicht mitten in einer HTTP-Antwort passiert.
extern volatile bool          gRebootRequest;
extern volatile bool          gFactoryRequest;
extern volatile unsigned long gRebootAt;
