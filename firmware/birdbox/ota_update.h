/*
 * ota_update.h - Selbstaktualisierung ueber GitHub Releases.
 *
 * Die Box fragt in einem einstellbaren Abstand bei der GitHub-API nach dem
 * neuesten Release des Projekts, vergleicht dessen Version mit der eigenen
 * und laedt bei Bedarf die Firmware in die freie OTA-Partition.
 *
 * Bewusst zweistufig: geprueft wird von sich aus, installiert nur, wenn du
 * es erlaubst. Die Verbindung zu GitHub ist zwar verschluesselt, aber das
 * Zertifikat wird nicht geprueft (dafuer muesste eine Wurzelinstanz mit im
 * Flash liegen und bei jedem Wechsel nachgezogen werden). Wer im eigenen
 * Netz mitschneiden kann, koennte der Box also eine fremde Firmware
 * unterschieben. Deshalb ist die automatische Installation aus, bis du sie
 * einschaltest - Nachsehen und Bescheidsagen ist gefahrlos.
 */
#pragma once

#include <Arduino.h>

enum UpdateState : uint8_t {
  UPD_IDLE = 0,      // nichts zu tun
  UPD_CHECKING,      // fragt gerade bei GitHub nach
  UPD_AVAILABLE,     // neuere Version liegt bereit
  UPD_DOWNLOADING,   // laedt und schreibt in die OTA-Partition
  UPD_DONE,          // fertig, Neustart faellig
  UPD_FAILED,        // Details in updateMessage()
  UPD_CURRENT,       // geprueft, schon aktuell
};

void        updateBegin();
void        updateLoop();

// Sofort nachsehen (aus dem Dashboard). Laeuft im Hintergrund weiter.
void        updateRequestCheck();
// Die gefundene Version installieren.
void        updateRequestInstall();

UpdateState updateStatus();
const char *updateMessage();
const char *updateLatestVersion();   // leer, solange nichts gefunden wurde
uint8_t     updateProgress();        // 0..100 waehrend des Ladens

// Angaben aus dem gefundenen Release. Leer bzw. 0, solange nichts gefunden
// wurde. Der Text ist gekuerzt - er soll im Dialog lesbar sein, nicht
// vollstaendig.
const char *updateNotes();           // Release-Text, auf 600 Zeichen gekappt
const char *updateDate();            // "2026-08-25"
uint32_t    updateSize();            // Bytes der .bin-Datei

// Vergleicht "1.4.0" mit "1.10.2" richtig - also zahlenweise, nicht als Text.
// Rueckgabe: <0 a aelter, 0 gleich, >0 a neuer.
int         versionCompare(const char *a, const char *b);
