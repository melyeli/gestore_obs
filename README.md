# OBS Universal Plugin Manager (OUPM) 0.1.0

Dock per OBS Studio che elenca i moduli caricati, i componenti che registrano e
genera i controlli per configurare sorgenti, filtri e transizioni.

## Stato delle verifiche

| Verifica | Esito |
|---|---|
| Compilazione e test automatici, Ubuntu 24.04, libobs 30.0.2 | superati |
| Caricamento, Dock e chiusura in OBS 30.0.2 (display virtuale) | superati, 0 leak |
| Controllo sintattico contro gli header di OBS 33.0.0 | superato (nessun link né esecuzione) |
| **Compilazione ed esecuzione su Windows 10/11** | **non eseguite** |

Target consigliato: **OBS 33.0**. Serve OBS 32 o successivo per sapere quale modulo
ha registrato ogni componente (`obs_source_get_module` e simili). Con versioni
precedenti i componenti finiscono in "Componenti non attribuiti", salvo `typeIds` in un adapter.

## Architettura

| Componente richiesto | Dove |
|---|---|
| Discovery Engine, Registry, Compatibility Checker | `src/core/registry.*` |
| Property Inspector, Dynamic UI Generator | `src/ui/property_panel.*` |
| Adapter Manager | `src/core/adapters.*`, `data/adapters/` |
| Configuration Manager, log | `src/core/config.*` |
| Event Manager | `src/plugin.cpp` |
| Interfaccia (Dock e finestra) | `src/ui/manager_widget.*` |

## Compilazione su Windows (procedura non ancora provata)

Requisiti: Visual Studio 2026 con C++, Windows SDK 26100, CMake, Git.
In "x64 Native Tools Command Prompt":

    git clone --recursive --branch 33.0.0 https://github.com/obsproject/obs-studio.git
    cd obs-studio
    cmake --preset windows-x64
    cmake --build build_x64 --config RelWithDebInfo --target obs-frontend-api
    cmake --install build_x64 --config RelWithDebInfo --component Development --prefix C:\obs-sdk

Il preset scarica le dipendenze in `obs-studio\.deps`. Poi, nella cartella di OUPM,
sostituendo i due nomi delle cartelle con quelli presenti in `.deps`:

    cmake -S . -B build -A x64 -DCMAKE_PREFIX_PATH="C:\obs-sdk;C:\obs-studio\.deps\<obs-deps-qt6-...>;C:\obs-studio\.deps\<obs-deps-...-x64>"
    cmake --build build --config RelWithDebInfo

## Installazione su Windows

Chiudi OBS e, da un prompt come amministratore:

    cmake --install build --config RelWithDebInfo --prefix C:\ProgramData\obs-studio\plugins

Risultato: `...\plugins\obs-universal-plugin-manager\` con la DLL e la cartella `data`.
Questo è il layout di OBS 33. OBS 32 e precedenti usano `bin\64bit\` per la DLL.

## Linux (provata)

    sudo apt install libobs-dev qt6-base-dev libsimde-dev cmake g++ ninja-build xvfb
    cmake -S . -B build -G Ninja -DOUPM_TESTS=ON
    cmake --build build
    xvfb-run -a ctest --test-dir build --output-on-failure

## Uso

Al primo avvio il Dock "Gestione plugin" si apre da solo; poi si trova nel menu
Pannelli (Docks). La finestra indipendente è in Strumenti > Gestione plugin (finestra).
"Applica" scrive solo i valori modificati; "Ripristina" torna ai valori che
l'istanza aveva quando l'hai selezionata. I pulsanti interni ai plugin agiscono subito.

## Adapter

File `.json` in `data/adapters/` oppure nella cartella utente
`%APPDATA%\obs-studio\plugin_config\obs-universal-plugin-manager\adapters\`
(prevale). Si rileggono con "Aggiorna".

    {
      "module": "nome-file-dll-senza-estensione",
      "typeIds": ["id_tipo"],
      "actions": [
        {"label": "Apri", "type": "menu", "target": ["Testo voce di menu"]},
        {"label": "Azione", "type": "proc", "target": "nome_proc"},
        {"label": "Sito", "type": "url", "target": "https://..."}
      ],
      "properties": [
        {"label": "Attivo", "type": "bool", "get": "plugin_get_x", "set": "plugin_set_x"}
      ]
    }

`properties` (bool, int, string) funziona solo se il plugin registra quelle
procedure nel proc handler di OBS, con il parametro `value`. `menu` dipende dal
testo, quindi dalla lingua: elenca tutte le varianti che ti servono.

## Limiti

- Impostazioni globali e finestre Qt proprie non sono leggibili in modo generico: serve un adapter.
- Output, encoder e servizi vengono elencati ma non modificati (si usano le impostazioni di OBS).
- Sono elencati solo i moduli caricati, non quelli disattivati o falliti.
- Script Lua/Python non sono moduli: i loro tipi risultano non attribuiti.
- Liste modificabili e frame rate vanno configurati dalla finestra originale.
- I testi dell'interfaccia sono in italiano, non ancora traducibili.
- Non c'è un Annulla dopo la chiusura del pannello: le modifiche applicate restano.
