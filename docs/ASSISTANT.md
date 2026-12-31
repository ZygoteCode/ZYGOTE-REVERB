# ZYGOTE REVERB — Assistente (v0.7)

Codice: `Source/DSP/Analysis/Assistant.*` (profilo e regole, v0.5), `Advisor.*` (il calcolo), `TasteFinder.*` (il gusto), `Rehearsal.*` (il motore che suona
fuori linea), `Source/Plugin/AssistantSession.*`, `Source/GUI/AssistantPanel.*`. Riga di comando: `zygote_reverb_advise`. Test: i casi `[assistant]`, `[advisor]` di
`ParameterTests.cpp`, `ReviewTests.cpp`, `AdvisorTests.cpp`, `AssistantTests.cpp`. Fonti:
[research/research_notes/Intelligenza artificiale nel riverbero/mix_aware_and_preference.md](research/research_notes/Intelligenza%20artificiale%20nel%20riverbero/mix_aware_and_preference.md).

## 1. Che cosa fa e che cosa non fa

Ascolta dieci secondi dell'ingresso, capisce che sorgente è, **calcola decine di migliaia di regolazioni su quella ripresa** e poi chiede: due alla volta, allo stesso volume,
quale ci sta meglio? Da poche risposte trova il gusto di chi ascolta. Nessuna rete neurale, nessun dato inviato.

Non esiste *la* regolazione giusta: chi mixa concorda su quando il riverbero è troppo, non su quale sia il migliore. Perciò l'assistente calcola una zona ragionevole e lascia scegliere
l'orecchio. La regolazione di prima resta sempre fra le scelte, alla fine si confronta *BEFORE* con *FOUND*, e *BACK* rimette tutto com'era: non si finisce mai con qualcosa di peggio.

L'audio arriva dalla stessa presa senza lock che alimenta lo spettro (`SpectrumTap`); i conti stanno su un filo in sottofondo, il filo audio non fa lavoro in più.

## 2. Profilo della sorgente

Serve almeno 1 s di segnale sopra −60 dBFS. Finestre di 10 ms.

| Grandezza | Definizione |
|---|---|
| Cresta dinamica | massimo dell'inviluppo a 30 ms sulla media di ogni secondo, mediana dei secondi (dB). Una nota tenuta ≈ 1 dB, un colpo > 6 dB |
| Attacchi al secondo | salite di 9 dB rispetto al minimo degli 80 ms precedenti, al più una ogni 100 ms, sul tempo in cui la sorgente suona (pause fino a 1 s comprese) |
| Centroide, pendenza | baricentro dello spettro a lungo termine; retta sui livelli in terzi d'ottava rispetto al rumore rosa, 63 Hz–12,5 kHz |
| Quota di voce | energia fra 200 Hz e 4 kHz × un peso che vale 1 fra 2 e 8 attacchi al secondo (le sillabe) |
| **Fermezza** (v0.7) | somiglianza dello spettro (150 Hz–4 kHz, logaritmo) con sé stesso 50 ms prima, mediana. Parlato 0,6, una nota tenuta 0,95 |
| **Aria che va e viene** (v0.7) | dispersione del livello sopra 4 kHz rispetto a quello sotto 2 kHz: 4–9 dB nel canto, oltre 11 dove ci sono colpi, dita e consonanti |
| **Caduta** (v0.7) | di quanto un suono è sceso 200 ms dopo il suo massimo: una corda pizzicata scende, una nota tenuta no |
| **Irregolarità** (v0.7) | dispersione dei terzi d'ottava fra 50 Hz e 10 kHz: un mix è uniforme, uno strumento no |

Il tipo si decide nell'ordine: **voce** — parole (fermezza < 0,72, 1,8–8 attacchi/s, quota di voce ≥ 0,6, cresta > 2,5 dB) o canto (aria < 9,5 dB, quota fra 200 Hz e 4 kHz ≥ 0,8, meno di 1,2 attacchi/s,
fermezza 0,5–0,95, cresta ≥ 2 dB, irregolarità ≥ 9,5 dB); **batteria** (cresta > 6 dB, 1–14 attacchi/s, quota di voce < 0,5, fermezza < 0,8); **mix** (irregolarità < 5,5 dB, quota < 0,8, fermezza < 0,9);
**note tenute** (cresta < 2,5 dB e meno di 1,5 attacchi/s, oppure fermezza ≥ 0,9, caduta < 5 dB e meno di 2,5 attacchi/s); altrimenti **corde e percussioni intonate**.

Su 192 registrazioni asciutte di tipo noto:

| | regole della 0.5 | della 0.7 |
|---|---|---|
| parlato riconosciuto come voce | 48 su 48 | 48 su 48 |
| canto riconosciuto come voce | 3 su 48 | 40 su 48 |
| note singole di strumenti prese per una voce | 37 su 48 | 1 su 48 |

Se l'orecchio sbaglia, il menu accanto a *LISTEN* lo corregge e le domande ricominciano.

## 3. La pratica: da dove si parte

B è la durata di un quarto al tempo dell'host.

| Tipo | Spazi confrontati | Decadimento | Pre-delay | Riverbero sotto la sorgente | Altro |
|---|---|---|---|---|---|
| voce | Plate, Hall | 1,2 s + 0,8·B, fra 1,4 e 2,6 s | un trentaduesimo, 40–120 ms | 13 LU | ducking 4 dB, low cut 150 Hz |
| batteria | Room, Plate | 1,2·B, fra 0,6 e 1,4 s | 8 ms | 15 LU | guardia dei transienti 6 dB |
| corde | Chamber, Hall | 1,4 s + B, fra 1,6 e 2,8 s | 25 ms | 14 LU | — |
| note tenute | Hall, Cathedral | 2,5 s + 2·B, fra 3 e 5,5 s | 20 ms | 11 LU | Motion 30 %, Modulation 40 % |
| mix | Hall, Room | 1,8 s | 15 ms | 18 LU | low cut 200 Hz |

- **Livello.** Nei mix giudicati da ingegneri il riverbero sta attorno a −14 LU dal resto; da −9 LU in su è sempre troppo (De Man, McNally e Reiss 2017).
- **Colore**: sorgente brillante → *High Decay* ×0,45; scura → ×0,75; altrimenti ×0,6.
- **Libera la sorgente**: il wet scende di 2–5 dB nelle due regioni, fra 200 Hz e 5 kHz, in cui la sorgente supera di più il rumore rosa (bande 7 e 8 dell'EQ d'uscita, che appartengono all'assistente).

## 4. Prevedere senza suonare (`Advisor`)

Un riverbero è la somma di moltissime onde piccole e casuali: le **energie si sommano**. In ogni banda

    dE/dt = −(13,8 / T60) E + G |sorgente|² .                                                           (1)

Quindi l'energia del riverbero su una ripresa si conosce senza renderla. Per 25 terzi d'ottava e 28 tempi di decadimento si tabulano una volta le code della ripresa; ogni regolazione è poi una somma pesata: qualche
decina di microsecondi. Che cosa fa ognuno dei nostri modelli a ogni grandezza si misura facendogli sentire un clic.

Per ogni regolazione, allo stesso volume del riverbero (energie pesate K):

| | |
|---|---|
| **spazio** `S` | quanto il riverbero aggiunge alla sonorità, `Σ (D+R)^0,3 − D^0,3`: quasi tutto fra un suono e l'altro |
| **copertura** `C` | quanta parte del dettaglio della sorgente (in sonorità, banda per banda) sta sotto il riverbero |
| **scontro** `K` | energia di note vecchie che suonano più forti di quelle nuove nella loro banda, mentre la sorgente suona |
| **fango, spruzzo** | quanto le medio-basse (150–480 Hz) e l'aria (5–12 kHz) pesano nel riverbero più che nella sorgente |

    punteggio = 2 ln S − n (1,2 ln C + ln K) − 0,03 (fango + 1)₊² − 0,03 (spruzzo + 2)₊² + ln (pratica)      (2)

`n` cresce col gusto per una sorgente *davanti*. I logaritmi fanno a una ripresa fitta e a una rada la stessa domanda: di quanto migliora, in proporzione? La pratica (§3) entra come una probabilità larga
(±35 % sul decadimento), quindi la ripresa la può spostare ma non stravolgere: pause lunghe chiedono code più lunghe, note che cambiano in fretta più corte.

La vincente passa poi **per il motore vero**: la sonorità del riverbero contro la sorgente si misura (ITU-R BS.1770) e il *Wet* si corregge. Il volume annunciato è misurato, non stimato; nei test sta entro 0,2 LU.

## 5. Trovare il gusto (`TasteFinder`)

Quattro direzioni, in unità che si sentono bene:

| | un'unità in più |
|---|---|
| quanto | +4 LU |
| lungo | decadimento ×1,73 |
| davanti | pre-delay ×1,9, prime riflessioni −2,5 dB, più ducking, peso maggiore a copertura e scontro |
| brillante | *High Decay* ×1,5; sotto lo zero anche un taglio degli acuti del wet |

Chi ascolta ha un punto preferito `t` e gradisce una regolazione `x` tanto meno quanto ne è lontana, `u(x) = −|x − t|²/2`. Fra A e B

    u(B) − u(A) = (B − A) · (t − (A + B)/2) ,                                                            (3)

sentito attraverso un rumore: ogni risposta («A di gran lunga, A, uguali, B, B di gran lunga») taglia lo spazio dei gusti possibili con un piano sfumato. Quanto siano sicure le orecchie di chi risponde si stima
insieme al resto. La probabilità di ogni gusto sta su una griglia di 17⁴ punti per tre livelli di sicurezza: conti esatti, niente numeri a caso, stesse risposte stesse domande. La coppia successiva
è quella la cui risposta dirà di più (in bit), sempre in una direzione sola, perché si giudica meglio.

Prima domanda: quale dei due spazi. Poi il gusto, fino a dieci domande o finché un'altra non cambierebbe nulla che si senta; ci si può fermare quando si vuole.

In simulazione (300 ascoltatori con gusti a caso e orecchie più o meno sicure) nove risposte al massimo lasciano meno del 40 % della distanza quadratica iniziale dal gusto vero (test).

**Regole del confronto.** Stesso volume (il più forte di due sembra il migliore: *Output* compensa). **Nessuna manopola si muove**: le regolazioni in prova passano fra le manopole e il motore (`Audition`), e solo *KEEP* le
sposta, in un passo di annulla. Così una sessione salvata a metà confronto, un rendering, un'automazione, un secondo *A/B* sanno solo ciò che l'utente ha scelto; una manopola che l'utente tocca torna sua, anche dopo
*KEEP*; se l'impostazione sotto viene sostituita (un preset, un altro slot) il confronto finisce e lo dice. Si sente solo a pagina aperta, mai in un rendering. Il lato in cui sta «di più» si alterna. Il gusto si ricorda per tipo di sorgente in `Documenti/ZYGOTE REVERB/Taste.json` (pesano le ultime cinque sessioni) e *FORGET* lo cancella.

## 6. Limiti

- Il modello (1) vale per code diffuse: shimmer, freeze, gate e i ritardi non vi rientrano, e l'assistente non li tocca. Spegne invece, e lo scrive, la convoluzione, che sarebbe un secondo riverbero sotto quello calcolato, e un flanger che con *Dry* giù porta il suono diretto: quella strada serve al riverbero, e *Dry* torna su.
- Sente la traccia, non il brano: in un mix fitto può servire più riverbero di quanto dica una voce sola. *HOW MUCH* serve a questo.
- Le unità del gusto e la zona di partenza vengono dalla letteratura e dalla pratica, non da prove d'ascolto nostre: quelle restano da fare.

## 7. Brevetti

Sui processori che riducono automaticamente e in continuo il mascheramento fra due tracce esistono brevetti attivi. Qui non c'è confronto fra tracce, né adattamento durante l'ascolto: l'utente avvia una misura dell'ingresso,
riceve proposte scritte e sceglie. La nota completa è in [RESEARCH.md](RESEARCH.md); non è un parere legale.
