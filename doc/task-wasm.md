Erstelle mir ein vollständiges, kompilierbares CMake-Demo-Projekt für das WASM Component Model. 

Das Projekt demonstriert die bidirektionale Kommunikation zwischen einer Host-Anwendung und einer WebAssembly-Komponente. 

### 1. Technische Vorgaben & Restriktionen
*   **Host-Umgebung:** Zwingend C++20. Nutze moderne Features (wie `std::format`, Lambdas, etc.). Die Wasmtime C-API (`wasmtime.h`) soll in einer sauberen C++-Klasse gekapselt werden.
*   **WASM-Gast (Komponente):** Zwingend C11. Keine C++-Laufzeitumgebung im WASM-Modul.
*   **Build-System:** Modernes CMake (Target-basiert).
*   **Absolute Restriktion:** Es darf im gesamten Projekt (Build-Skripte, Helper, Code-Generierung) absolut kein Python verwendet werden. Alle Automatisierungen müssen rein über CMake `add_custom_command` oder native Shell-Befehle gelöst werden.

### 2. Projektstruktur
Das Projekt soll folgende Struktur aufweisen:
/
├── CMakeLists.txt
├── wit/
│   └── worker.wit
├── host/
│   └── main.cpp
└── guest/
    └── worker.c

### 3. Der Vertrag (WIT)
Erstelle eine Datei `worker.wit` (Package: `demo:worker@1.0.0`), die eine `world` definiert. 
*   Sie importiert eine Funktion `report-progress(step: u32)`, die von der Host-Umgebung bereitgestellt wird.
*   Sie exportiert eine Funktion `do-work(total-steps: u32)`, die vom Host aufgerufen wird.

### 4. Der C11-Gast (guest/worker.c)
*   Soll den von `wit-bindgen` generierten C-Header nutzen.
*   Implementiert `do-work`: Eine einfache Schleife von 1 bis `total-steps`. In jedem Schleifendurchlauf wird ein bisschen simuliert gearbeitet und der Import `report-progress` mit dem aktuellen Schritt aufgerufen.

### 5. Der C++20-Host (host/main.cpp)
*   Initialisiert die Wasmtime-Engine.
*   Implementiert eine C++20-Klasse `WasmProcessor`.
*   Registriert eine zustandslose C-Callback-Funktion (oder ein C++20 Lambda ohne Captures) im Wasmtime-Linker für den Import `report-progress`.
*   Das Callback muss den `this`-Pointer aus dem `env`-Parameter extrahieren, um den Aufruf an eine Member-Funktion `void on_progress_reported(uint32_t step)` weiterzuleiten, welche den Schritt per `std::cout` und `std::format` ausgibt.
*   Lädt die WebAssembly-Komponente, instanziiert sie und ruft `do-work(5)` auf.

### 6. CMake-Logik
Schreibe eine `CMakeLists.txt`, die Folgendes automatisiert:
1.  **Gast:** Führt `wit-bindgen c` aus, um die C11-Header/Quellcodes zu generieren.
2.  **Gast:** Kompiliert `worker.c` und die generierten C-Dateien mit Clang für das Target `wasm32-unknown-unknown` zu einem Core-WASM-Modul.
3.  **Gast:** Führt `wasm-tools component new` aus, um das Core-WASM in eine echte Komponente (`worker.wasm`) umzuwandeln.
4.  **Host:** Kompiliert `main.cpp` mit C++20 und linkt gegen die `wasmtime`-Bibliothek.
5.  Stelle sicher, dass die kompilierte `worker.wasm` im selben Verzeichnis wie das fertige Host-Binary landet.

Gib mir den kompletten Code für alle Dateien sowie die notwendigen Befehle zur Vorbereitung (z.B. Installation von `wit-bindgen` und `wasm-tools` via `cargo`, Herunterladen der Wasmtime C-API).
