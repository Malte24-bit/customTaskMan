# CPU- und RAM-Auslastung verstehen

Diese Datei erklärt, was in `metrics.c` passiert und welche Konzepte du dafür kennen musst.

## 1. Überblick

Das Programm macht drei Dinge:

- zeigt RAM-Informationen an
- liest CPU-Auslastung aus
- zeigt ein paar Systemdaten wie Prozessoranzahl und Architektur

Das ist typischer Windows-Systemprogrammierung-Code in C.

## 2. RAM-Auslastung

```c
MEMORYSTATUSEX memInfo;
memInfo.dwLength = sizeof(MEMORYSTATUSEX);

if (GlobalMemoryStatusEx(&memInfo)) {
    printf("Memory Load: %lu%%\n", memInfo.dwMemoryLoad);
    printf("Total Physical: %llu GB\n", memInfo.ullTotalPhys / (1024 * 1024 * 1024));
}
```

### Was passiert hier?

- `MEMORYSTATUSEX` ist eine Struktur aus der Windows-API.
- Sie enthält Informationen über den RAM.
- `dwLength` muss gesetzt werden, damit Windows weiß, wie groß die Struktur ist.
- `GlobalMemoryStatusEx(&memInfo)` fragt das Betriebssystem nach dem Speicherstatus.
- Danach liest man die Felder aus:
  - `dwMemoryLoad` = RAM-Auslastung in Prozent
  - `ullTotalPhys` = totaler RAM
  - `ullAvailPhys` = verfügbarer RAM

### Wichtige Konzepte

- Struktur (`struct`)
- Adressen (`&memInfo`)
- Windows-API-Funktionen
- Daten auslesen und ausgeben

---

## 3. CPU-Auslastung

```c
static ULONGLONG prevTotal = 0, prevIdle = 0;
FILETIME idle, kernel, user;

GetSystemTimes(&idle, &kernel, &user);

ULONGLONG idleTicks = FileTimeToInt64(idle);
ULONGLONG totalTicks = FileTimeToInt64(kernel) + FileTimeToInt64(user);

ULONGLONG totalDelta = totalTicks - prevTotal;
ULONGLONG idleDelta = idleTicks - prevIdle;

*outPct = 1.0f - (float)idleDelta / (float)totalDelta;
```

### Was bedeutet das?

`GetSystemTimes()` liefert drei Werte:

- `idle`: Wie lange der Prozessor im Leerlauf war
- `kernel`: Wie lange im Kernel-Modus gearbeitet wurde
- `user`: Wie lange im Benutzer-Modus gearbeitet wurde

Die CPU arbeitet also in zwei großen Zuständen:

- Benutzerzeit
- System-/Kernel-Zeit
- Idle-Zeit (nichts zu tun)

### Warum Differenz berechnen?

Wenn du nur einen einzelnen Messwert nimmst, weißt du nicht, wie viel die CPU in einem Zeitraum gearbeitet hat. Deshalb nimmt man zwei Messungen und bildet den Unterschied:

```c
idleDelta = aktuelleIdle - vorherigeIdle
```

```c
totalDelta = aktuelleGesamtzeit - vorherigeGesamtzeit
```

Das ist ein klassischer “Delta-Ansatz”:

- Wie viel Zeit ist vergangen?
- Wie viel davon war Idle?
- Der Rest war aktive CPU-Arbeit.

### Warum `1 - idle/total`?

Wenn der Prozessor 30% der Zeit Idle war, dann war er 70% aktiv. Deshalb ist die Formel:

```c
CPU-Last = 1 - idleTime / totalTime
```

Das liefert Werte zwischen 0 und 1:

- `0.0` = CPU fast komplett idle
- `1.0` = CPU voll ausgelastet

### Wichtige Konzepte

- Zeitmessung in Betriebssystemen
- Deltas / Differenzen zwischen zwei Messzeitpunkten
- 64-Bit-Zahlen
- Bit-Operationen
- CPU-Last als Verhältnis von Aktivität zu Gesamtzeit

---

## 4. Warum `FILETIME` und `FileTimeToInt64`?

```c
static ULONGLONG FileTimeToInt64(FILETIME ft) {
    return ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
}
```

`FILETIME` ist kein normaler integer-Wert. Es ist eine Windows-Struktur mit zwei 32-Bit-Werten:

- `dwLowDateTime`
- `dwHighDateTime`

Zusammengesetzt ergibt das ein 64-Bit-Wert.

Warum? Weil Windows-Zeitwerte oft sehr groß sind und man sie als 64-Bit-Werte vergleichen muss.

### Was macht der Code?

```c
ft.dwHighDateTime << 32
```

Das verschiebt die obere Hälfte um 32 Bit nach links.

Dann setzt man die untere Hälfte mit `|` dazu:

```c
((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime
```

Damit entsteht ein einzelner 64-Bit-Wert.

### Wichtige Konzepte

- Bitshift (`<<`)
- Bitwise OR (`|`)
- 64-Bit-Arithmetik
- Typumwandlungen

---

## 5. `SYSTEM_INFO`

```c
SYSTEM_INFO si;
GetSystemInfo(&si);

printf("Number of logical processors: %lu\n", si.dwNumberOfProcessors);
printf("Page size: %lu bytes\n", si.dwPageSize);
```

Das ist eine andere Windows-Struktur. Sie liefert Informationen über das System:

- Anzahl der logischen CPU-Kerne
- Seitengröße
- Architektur
- Speicheradressen

Das ist nützlich, wenn man wissen will, auf welchem Rechner das Programm läuft und wie viele Rechenkerne verfügbar sind.

---

## 6. Was heißt “Systemprogrammierung” hier?

Das ist kein normales Anwendungsprogramm wie “Hallo Welt!”.

Das Programm greift direkt auf Betriebsystem-APIs zu und liest Systemdaten. Das ist typischer Code für:

- Monitoring-Tools
- Task-Manager
- Performance-Metriken
- Diagnostik
- Betriebssystem-Interna

---

## 7. Die wichtigsten Lernkonzepte

Wenn du das verstehen willst, solltest du diese Themen lernen:

1. C-Grundlagen
   - Variablen
   - Datentypen
   - Funktionen
   - `if`, `for`, `while`

2. Pointer
   - `&var`
   - `*ptr`
   - warum Adressen wichtig sind

3. Strukturen (`struct`)
   - `MEMORYSTATUSEX`
   - `SYSTEM_INFO`
   - `FILETIME`

4. 64-Bit-Zahlen
   - `ULONGLONG`
   - Warum Zahlen größer als 32 Bit sind

5. Bitoperationen
   - `<<`
   - `|`
   - Verschieben und Zusammenbauen von Bits

6. Windows-API
   - `GetSystemTimes`
   - `GlobalMemoryStatusEx`
   - `GetSystemInfo`

7. Zeitberechnung mit Deltas
   - vorheriger Wert minus aktueller Wert
   - warum so etwas in Performance-Tools wichtig ist

8. Fehlerbehandlung
   - Rückgabewerte prüfen
   - `GetLastError()` verstehen

---

## 8. Kurz gesagt

Das Programm macht nichts Magisches. Es fragt das Betriebssystem nach Systemdaten und berechnet Unterschiede zwischen zwei Messzeitpunkten:

- RAM: ganz einfach über `GlobalMemoryStatusEx`
- CPU: über Zeitdifferenzen mit `GetSystemTimes`
- Prozessorinfos: über `GetSystemInfo`

Der Schlüssel ist, dass der Code in der Regel so funktioniert:

1. Messung holen
2. Unterschied zum vorherigen Wert berechnen
3. Ergebnis in Prozent oder Zahlen umwandeln
4. Ausgeben

---

## 9. Einfache Merksätze

- `GetSystemTimes` gibt CPU-Zeiten zurück.
- `GlobalMemoryStatusEx` gibt RAM-Zahlen zurück.
- `GetSystemInfo` gibt Hardware- und Prozessordaten zurück.
- `Delta` bedeutet: Unterschied zwischen zwei Messungen.
- `FILETIME` ist ein Windows-Zeitformat, das als 64-Bit-Wert zusammengesetzt wird.

---

## 10. Nächster Lernschritt

Wenn du das wirklich verstehen willst, dann lerne diese Reihenfolge:

1. C Grundlagen
2. Pointer
3. Structs
4. Bitoperationen
5. Windows-API
6. CPU-/Speicher-Metriken

Dann wird dir dieser Code plötzlich viel klarer.
