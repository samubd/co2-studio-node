# CLAUDE.md — co2-studio-node

Nodo di telemetria CO₂ basato su sensore Sensirion SCD41 e Wemos S2 mini (ESP32-S2).

## Regole di progetto

1. **Spec-driven development.** Niente codice senza una specifica approvata. Per ogni step o feature
   si crea `specs/<NNN>-<nome>/` con:
   - `requirements.md`: cosa si vuole ottenere e criteri di accettazione verificabili;
   - `design.md`: come lo si realizza (moduli, interfacce, pin, scelte tecniche);
   - `tasks.md`: elenco di task piccoli, ognuno con il proprio criterio di verifica.

   La specifica di partenza è in [kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md](kb/raw/specifiche-tecniche-nodo-co2-esp32s3-scd41.md).

2. **Hardware target: Wemos S2 mini (ESP32-S2)**, non ESP32-S3 come scritto nella specifica originale.
   Ogni requisito che cita l'ESP32-S3 va riletto in funzione dell'S2 mini (single-core, niente
   Bluetooth, USB nativa, pinout e regolatore della board). Le differenze vanno documentate nella KB.

3. **Pianifica prima di sviluppare.** Presenta il piano all'utente e attendi l'approvazione prima di
   implementare.

4. **Testa ogni passaggio.** Un task è chiuso solo quando il suo test è passato e l'esito è stato
   registrato nella KB.

5. **Documenta ogni passaggio** nella knowledge base `kb/`, seguendo le convenzioni di
   [kb/README.md](kb/README.md).

6. **Knowledge base a molti file piccoli** (approccio "LLM wiki"). Per cercare un'informazione leggi
   prima [kb/index.md](kb/index.md), poi apri solo le pagine che ti servono. Non creare pagine
   monolitiche: una pagina, un argomento.

7. **Delega sviluppo e test a Sonnet o Haiku** tramite subagent, passando sempre `model` in modo esplicito:
   Haiku per lookup e task meccanici, Sonnet per implementazione, debug ordinario e test.
   Il modello principale pianifica, rivede e integra il lavoro.
