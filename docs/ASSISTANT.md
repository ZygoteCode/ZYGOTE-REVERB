# ZYGOTE REVERB — Assistente

Codice: `Source/DSP/Analysis/Assistant.*`, `Source/GUI/AssistantPanel.*`. Test: i casi `[assistant]` di `ParameterTests.cpp` e
`ReviewTests.cpp`.

## 1. Che cosa fa e che cosa non fa

Ascolta 8 secondi dell'ingresso, descrive la sorgente con poche grandezze misurabili e propone una
regolazione completa del riverbero, con le ragioni. **Regole esplicite**: nessuna rete neurale, nessun dato
inviato, nessun confronto con prodotti di terzi. È un punto di partenza, non un giudizio.

L'audio arriva dalla stessa presa senza lock che alimenta lo spettro (`SpectrumTap`); l'analisi gira sul
thread dei messaggi, il thread audio non fa lavoro in più. *Apply* è un solo passo di annulla.

## 2. Profilo della sorgente

Serve almeno 1 s di segnale sopra −60 dBFS. Finestre di 10 ms.

| Grandezza | Definizione |
|---|---|
| Cresta dinamica | massimo dell'inviluppo a 30 ms sulla media di ogni secondo, mediana dei secondi (dB). Una nota tenuta ≈ 1 dB, un colpo > 6 dB; i battimenti si mediano via |
| Attacchi al secondo | salite di 9 dB rispetto al minimo degli 80 ms precedenti, al più una ogni 100 ms, sul tempo in cui la sorgente suona (pause fino a 1 s comprese) |
| Centroide | baricentro dello spettro a lungo termine (finestre di Hann di 0,17 s, 8192 campioni a 48 kHz, 50 %) |
| Pendenza | retta sui livelli in terzi d'ottava rispetto al rumore rosa, 63 Hz–12,5 kHz (dB/ottava) |
| Quota di voce | energia fra 200 Hz e 4 kHz × un peso che vale 1 fra 2 e 8 attacchi al secondo (le sillabe) |

Il tipo si decide nell'ordine: *drums* (cresta > 6 dB, 1–14 attacchi/s, quota di voce < 0,5), *vocal* (quota
≥ 0,45 e cresta > 2,5 dB), *sustained* (cresta < 2,5 dB e meno di 1,5 attacchi/s), *plucked* (cresta ≥ 4 dB),
altrimenti *full mix*.

## 3. Regole

B è la durata di un quarto al tempo dell'host.

| Tipo | Spazio | Decadimento | Pre-delay | Altro |
|---|---|---|---|---|
| drums | Room | 1,2·B, fra 0,6 e 1,4 s | 8 ms | guardia dei transienti 6 dB |
| vocal | Plate | 1,2 s + 0,8·B, fra 1,4 e 2,6 s | un trentaduesimo, 40–120 ms | de-esser 4 dB, medio-basse 3 dB, ducking 4 dB, low cut 150 Hz |
| sustained | Hall | 2,5 s + 2·B, fra 3 e 5,5 s | 20 ms | Motion 30 %, Modulation 40 % |
| plucked | Chamber | 1,4 s + B, fra 1,6 e 2,8 s | 25 ms | — |
| full mix | Hall | 1,8 s | 15 ms | livello basso, low cut 200 Hz |

- **Colore**: sorgente brillante (centroide > 3 kHz o pendenza > −1 dB/ottava) → *High Decay* ×0,45; scura
  (centroide < 1,2 kHz) → ×0,75; altrimenti ×0,6.
- **Libera la sorgente**: fra 200 Hz e 5 kHz si cercano le due regioni in cui la sorgente supera di più il
  rumore rosa (almeno 2 dB, distanti almeno un'ottava); il **wet** viene ridotto lì di 2–5 dB con le bande 7 e 8
  dell'EQ d'uscita (campane, Q 1,4). È un EQ **statico**, calcolato una volta dall'ascolto e modificabile.
- Ogni proposta è completa: i controlli che una regola non usa tornano neutri, così il risultato non dipende
  dalle proposte precedenti. Le bande 7 e 8 dell'EQ d'uscita appartengono all'assistente.

## 4. Brevetti

Sui processori che riducono automaticamente e in continuo il mascheramento fra due tracce esistono brevetti
attivi. Qui non c'è confronto fra tracce, né adattamento durante l'ascolto: l'utente avvia una misura
dell'ingresso, riceve una proposta scritta e decide se applicarla. La nota completa è in
[RESEARCH.md](RESEARCH.md); non è un parere legale.
