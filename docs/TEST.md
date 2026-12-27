# Procedura di test

"Auto" = eseguito da `tests/test_core.cpp`. "OBS" = provato in OBS 30.0.2 su Linux.
"Manuale" = da fare, in particolare su Windows.

| # | Verifica | Stato | Passi manuali |
|---|---|---|---|
| 1 | Avvio | OBS | Nel log compare `[oupm] caricato` |
| 2 | Dock visibile | OBS | Primo avvio, o menu Pannelli |
| 3 | Moduli rilevati | OBS + Auto | Confronta con "Loaded Modules" nel log |
| 4 | Componenti identificati | Auto (via adapter) | Su OBS 33, `image-source` deve elencare le sue sorgenti |
| 5 | Proprietà visualizzate | Auto (int, bool) | Aggiungi una sorgente Colore e selezionala |
| 6 | Istanza corretta | Auto | Due sorgenti Colore: modificane una sola |
| 7 | Persistenza | Manuale (auto solo per le preferenze) | Applica, riavvia OBS, ricontrolla |
| 8 | Nuovo plugin | Auto (caricamento modulo) | Installa un plugin, riavvia: compare con "(nuovo)" |
| 9 | Plugin senza configurazione | Auto | Selezionalo: nessun errore |
| 10 | Chiusura senza crash | OBS | Chiudi anche con modifiche non applicate e finestra aperta |

Da provare a mano anche: ogni tipo di controllo, rimozione di un filtro mentre è
selezionato, cambio di raccolta scene, azione dell'adapter obs-websocket.
