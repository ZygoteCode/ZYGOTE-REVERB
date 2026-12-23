# ZYGOTE REVERB — Sistema EQ

Stato: **implementato** nella v0.3; bande matched, cascata vettoriale e decay EQ a passi nella v0.4. Codice: `Source/DSP/Eq/` (`EqBand`, `ParametricEq`, `GraphicEq`),
`Source/DSP/Delay/FeedbackEq.h`, il decay EQ in `Source/DSP/Reverb/FDN/FeedbackDelayNetwork.*`, la
modulation EQ in `Source/DSP/Modulation/ChorusEngine.*` e `FlangerEngine.*`; interfaccia in
`Source/GUI/EqDisplay.*` (display unificato) e `Source/GUI/EqPanel.*` (pannello EQ). Test:
`Tests/Unit/EqTests.cpp`, i casi "decay EQ" di `FdnTests.cpp`, "feedback EQ" di `TimeEffectsTests.cpp`,
"modulation EQ" di `SmartTests.cpp`. Ricerca: report
[EQ di riverbero e controlli intelligenti](research/reports/EQ%20di%20riverbero%20e%20controlli%20intelligenti.md)
e note in `docs/research/research_notes/EQ di riverbero e controlli intelligenti/`.

La specifica (§6) chiede EQ distinti per posizione e un decay EQ che "non deve essere confuso con un EQ
applicato all'uscita". ZYGOTE REVERB tiene quindi separate tre famiglie con tolleranze diverse:

| Famiglia | Dove | Cosa cambia | Errore che conta |
|---|---|---|---|
| EQ di tono (parametrici, grafici) | ingresso, early, late, delay, uscita | il livello per frequenza, una volta | dB sulla risposta |
| Decay EQ | dentro le linee dell'FDN | il tempo di decadimento per frequenza | % di T60 (JND ≈ 5 %) |
| Feedback EQ | dentro i loop di delay e ping-pong | il colore di ogni ripetizione | guadagno di picco del loop (< 1) |

## 1. Posizioni nel flusso del segnale

```
input ─► gain ─► [EQ INPUT grafico] ─► [EQ INPUT par.] ─► de-esser ─► guardia transienti ─┬─► EARLY ─► [EQ EARLY] ─┐
                                                                                         ├─► LATE (decay EQ dentro) ─► [EQ LATE] ─┤
                                                                                         ├─► DELAY / PING-PONG (feedback EQ dentro) ─► [EQ DELAY] ─┤
                                                                                         └─► altri nodi ─────────────────────────────┤
                                                                                                               bus wet ◄─────────────┘
bus wet ─► low/high cut ─► tamer low-mid / damping adattivo ─► [EQ OUTPUT grafico] ─► [EQ OUTPUT par.] ─► ducking ─► M/S ─► output
```

- **INPUT**: prima di ogni nodo (prima l'EQ grafico, poi il parametrico); modella ciò che entra in
  riverbero, delay e modulazioni; il percorso dry non passa di qui.
- **EARLY**: sull'uscita del nodo early reflections, dopo il suo livello.
- **LATE**: sull'uscita della coda (risposta statica: il tempo di decadimento lo cambia il decay EQ, §5).
- **DELAY**: sulle uscite di delay e ping-pong (due istanze con le stesse impostazioni).
- **OUTPUT**: sul bus wet, dopo i low/high cut, gli stadi dinamici e l'EQ grafico d'uscita, prima del
  ducking e della larghezza.
- **FEEDBACK**: dentro i loop di delay e ping-pong (§6).

Ogni EQ di nodo entra nell'analisi di stabilità del grafo ZUEIM: il bound γ del nodo è moltiplicato
per il guadagno massimo dell'EQ (`maxGainOf`, griglia di 160 frequenze + 0,5 dB di margine), quindi
un boost dentro un ciclo del grafo è visto dal Cycle Guard ([ROUTING.md](ROUTING.md)).

## 2. Bande parametriche (`EqBand`)

Ogni banda è un filtro a variabili di stato TPT (Zavalishin) con mixing di Simper:
`y = m0·x + m1·v1 + m2·v2`, `g = tan(π f/fs)`, `k = 1/Q`. Con i coefficienti di Simper la risposta è
**esattamente** quella dei biquad RBJ (i test confrontano le risposte complesse: scarto < 1e−6), ma la
struttura resta stabile sotto modulazione veloce di frequenza e Q.

| Tipo | Realizzazione | Note |
|---|---|---|
| Bell | m0 = 1, m1 = k(A²−1), m2 = 0 con k = 1/(Q·A), A = 10^(g/40) | guadagno ±24 dB |
| Low / High Shelf | shelf di Simper, pendenza da Q | |
| Low Cut / High Cut 12 dB | HP / LP del 2° ordine | Q = risonanza |
| Low Cut / High Cut 24 dB | due stadi Butterworth (Q 0,5412 e 1,3066), il secondo scalato da Q/0,7071 | risonanza sullo stadio ad alto Q |
| Notch | m1 = −k | |
| Band Pass | m1 = k | picco 0 dB |
| Tilt | high shelf × 10^(−g/40): pivot alla frequenza, ±g/2 ai due estremi | |

**Modi stereo** per banda: Stereo (entrambi i canali), Mid, Side, Left, Right. Mid/Side usano la
codifica M = (L+R)/2, S = (L−R)/2; per l'analisi la banda è una matrice 2×2 (per Mid:
[[(h+1)/2, (h−1)/2], [(h−1)/2, (h+1)/2]]); il guadagno massimo dell'EQ stereo è il valore singolare
massimo del prodotto delle matrici.

**Transizioni (v0.6)**: ogni cambio costruisce una seconda cascata finita accanto a quella che suona e passa dall'uscita vecchia alla nuova in
30 ms lungo `softStep`: le due sono esatte in ogni istante, un cambio di tipo o di modo stereo non passa più dal silenzio, e del click di
coefficienti in movimento non resta nulla sopra −120 dB. Una banda che si muove poco riparte dallo stato di quella che sostituisce. Finché i cambi
continuano ad arrivare (una manopola che gira, una modulazione), ogni dissolvenza dura quanto il tempo passato dal cambio precedente, da 5 a 80 ms, ed è una
retta (`FadeCourse`): il guadagno segue il controllo invece di campionarlo ogni 30 ms. Una campana modulata di ±6 dB arriva ai suoi estremi entro 0,6 dB
fino a 5 Hz ed entro 2 dB a 16 Hz (test). L'EQ grafico fa lo stesso.

**Levigatura (fino alla v0.5)**: frequenza (in log), guadagno e Q (in log) seguivano un glide di 20 ms aggiornato ogni 16
campioni; on/off, tipo e modo stereo passano per un crossfade, così nessun cambio produce click. EQ
spento o tutte le bande spente = bypass esatto (verificato dai test).

**Bande matched (v0.4, motore Current).** La trasformata bilineare di RBJ comprime la risposta verso
Nyquist: a 44,1 kHz una bell a 10 kHz devia fino a 6,5 dB dal prototipo analogico entro 20 kHz, e un
passa-basso cade a zero a Nyquist. Ora i poli vengono dalla z-trasformata matched del prototipo e gli
zeri da una corrispondenza in modulo (M. Vicanek, *Matched Second Order Digital Filters*, 2016), nella
forma |B|² = B0 φ0 + B1 φ1 + B2 φ2 (φ1 = sin²(ω/2), φ0 = 1 − φ1, φ2 = 4 φ0 φ1):

- bell: guadagno unitario in continua, guadagno di picco esatto e tangente orizzontale al centro;
- passa-alto: doppio zero in continua, guadagno esatto al taglio; notch: zeri sul cerchio unitario;
- shelf, tilt, passa-basso, passa-banda: esatti in continua, B1 e B2 ai minimi quadrati dell'errore
  relativo su 12 frequenze fino a Nyquist;
- numeratore a fase minima; un taglio è l'inverso esatto dello stesso boost; 0 dB è trasparente.

La sezione è poi convertita nella stessa struttura SVF, quindi levigatura e automazione non cambiano.

Shelf e tilt con Q > 1: dodici punti possono mancare una risonanza stretta, e vicino a Nyquist il modulo
cercato può non avere una sezione a fase minima (un taglio ne farebbe un filtro instabile). Per questi si
confrontano tre progetti con il prototipo, anche dove si nasconde una risonanza (l'estremo del numeratore), e si
tiene il più vicino: la corrispondenza qui sopra, gli **zeri matched** (z-trasformata anche per gli zeri) e il
bilineare, obbligato se una risonanza stretta cade a Nyquist. Errore fino a 20 kHz al 95° percentile per Q 6–30:
circa 1,1 dB (bilineare 11 dB). Verifica: 60.000 progetti casuali di ogni tipo (Q 0,1–40, ±30 dB, 44,1–192 kHz)
tutti stabili, nessuna risonanza più di 6 dB sopra quella del prototipo.

| 44,1 kHz, errore massimo fino a 20 kHz (prototipo sopra −30 dB) | f0 4 kHz | 8 kHz | 10 kHz | 16 kHz |
|---|---|---|---|---|
| Bell (Q 0,5–8, ±12 dB) — matched / bilineare | 0,6 / 2,0 dB | 1,0 / 5,2 | 1,0 / 6,5 | 0,6 / 8,0 |
| High shelf ±12 dB | 0,1 / 0,4 | 0,2 / 1,2 | 0,2 / 1,9 | 0,4 / 4,6 |
| High cut 12 dB | 0,9 / 27 | 0,9 / 26 | 0,9 / 26 | 1,1 / 22 |

Lo stesso progetto vale per low/high cut del bus wet e del nodo CONV. Il motore *Classic 0.3* conserva le
bande bilineari.

**High cut a 24 dB/ottava (v0.5).** I due stadi si progettano insieme: i due numeratori sono i minimi quadrati alternati
della risposta di potenza del prototipo, anche ripesati verso gli errori maggiori, e si tiene il migliore. Errore massimo fino a
20 kHz su 6700 progetti per frequenza (taglio 200 Hz–20 kHz, Q 0,1–12): **0,96 dB** a 44,1 kHz (v0.4: 1,66), **0,37 dB** a 48 kHz
(0,60), sotto 0,01 dB da 88,2 kHz in su. Mentre il taglio si muove, i minimi quadrati si risolvono una volta sola, per il
traguardo: per strada lavorano i due stadi *matched* più la differenza dei guadagni d'uscita, che scorre con loro. Il low cut resta quello *matched* (0,83 dB fino a
un taglio di 15 kHz; con risonanza forte a 18 kHz e 44,1 kHz può mancare fino a 1,8 dB).

## 3. EQ grafico (`GraphicEq`)

10 bande (ottave), 15 (2/3 d'ottava) o 31 (1/3 d'ottava) sulle frequenze ISO 266; range ±6/±12/±18 dB;
modi stereo come sopra. Le bande sono bell SVF; i loro guadagni non sono i valori dei cursori ma la
soluzione di un problema ai minimi quadrati sulla **matrice d'interazione** (metodo "accurate cascade
graphic EQ", Välimäki & Liski 2017, e Liski & Välimäki 2017 per le versioni a terzi d'ottava):

1. la risposta in dB di ogni bell, prototipo a guadagno noto, è campionata ai centri e ai punti medi
   tra i centri (pesi uguali);
2. i guadagni si ottengono con l'operatore dei minimi quadrati calcolato una volta in preparazione, poi
   raffinati iterando sulla **risposta vera** della cascata: g ← g + F (t − D(g)). Stessa precisione della
   v0.3 senza ricostruire la matrice: 15 µs invece di circa 120 per 31 bande;
3. guadagni delle bell limitati a ±48 dB (le configurazioni alternate a 31 bande ne richiedono ~37).

Il Q di ogni banda segue una regola sul vicino in frequenza **pre-distorta** (bilineare), così la stessa
progettazione vale da 44,1 a 192 kHz: ρ = tan(πf_m/fs)/tan(πf_{m−1}/fs), Q = 1/(ρ^0,7 − ρ^−0,7).

Accuratezza misurata (test `EqTests`, tutte le configurazioni 10/15/31 bande × 44,1–192 kHz, cursori
casuali e alternati):

| Range | Errore massimo ai centri | Errore massimo tra i centri |
|---|---|---|
| ±12 dB | < 1,0 dB | < 1,25 dB |
| ±18 dB | 1,1–1,3 dB | 2,7–3,3 dB |

Oltre ±12 dB l'errore tra i centri è strutturale (le bell del 2° ordine non riescono a seguire salti di
36 dB tra bande adiacenti): la ricerca riporta ~2,2 dB a ±15 e ~4,1 dB a ±18 per l'ACGE pubblicato. Il
range ±18 dB resta disponibile ma è documentato come meno preciso. Cambi di numero di bande o di modo
stereo passano per una dissolvenza (fade-out, cambio, fade-in); i cursori scorrono in 20 ms, e dalla v0.5 i coefficienti vanno in linea
retta da un passo di 16 campioni al successivo, campione per campione.

**Range ±18 dB (v0.5).** Con il range pieno dieci o quindici campane non bastano a seguire cursori vicini opposti: l'errore
arrivava a 2,9 dB. Il motore *Current* mette una campana su ogni centro **e** su ogni punto medio geometrico, con peso 1 ai
centri e ai punti medi e 0,2 altrove nei minimi quadrati. Errore massimo a ±18 dB su 10/15/31 bande e 44,1–192 kHz: **0,35 dB
ai centri e 0,30 dB in mezzo**. ±6 e ±12 dB sono quelli della v0.4.

### 3.1 Elaborazione a blocchi (v0.4)

`GraphicEq` e `ParametricEq` lavorano a blocchi su una cascata SVF comune (`SvfCascade`, kernel SSE2 e
AVX2 con risultato identico). Gli stadi di un gruppo elaborano campioni consecutivi nello stesso istante
(stadio j sul campione i − j): la lunga catena di dipendenze di una cascata seriale si paga una volta per
gruppo di 8 stadi invece che per stadio. Correzione: nella v0.3 un cambio di modo stereo dell'EQ grafico in
funzione lo lasciava escluso fino al movimento di un cursore.

## 4. EQ parametrici per posizione

Ogni posizione ha 8 bande (FEEDBACK: 3), un interruttore generale e, per banda: on, tipo, frequenza
(10 Hz–20 kHz), guadagno (±24 dB), Q (0,1–18), modo stereo. Valori predefiniti: bande spente, con un
punto di partenza sparso sullo spettro (low cut 40 Hz, low shelf 120 Hz, bell a 300, 800, 2000 e
5000 Hz, high shelf 10 kHz, high cut 16 kHz; FEEDBACK: low shelf 300 Hz, bell 1,5 kHz, high shelf
6 kHz), così che accendere una banda dia subito qualcosa di sensato. Tutti i parametri sono
automatizzabili.

## 5. Decay EQ (dentro l'FDN)

Il decay EQ cambia **quanto dura** ogni banda, non il suo livello: agisce sui filtri d'attenuazione delle
linee dell'FDN, che per un T60(f) richiesto devono perdere 60·m/(fs·T60(f)) dB per passaggio
(m = lunghezza della linea). Controlli:

- **10 moltiplicatori grafici** (31,5 Hz … 16 kHz, ottave), ×0,25 … ×4 rispetto al decadimento a tre
  bande impostato nel pannello Reverb;
- **2 bande parametriche** decay (on, frequenza, Q 0,2–12, moltiplicatore ×0,1–×4).

Progettazione per linea, in due stadi:

1. **base**: guadagno broadband e shelf del decadimento a tre bande (come in v0.1–v0.2);
2. **correzione**: il residuo in dB, A_base(f)·(1/scala(f) − 1), è approssimato da 10 bell d'ottava
   (minimi quadrati pesati con 1/perdita², cioè sull'errore relativo di T60; Q dalla stessa regola
   pre-distorta dell'EQ grafico) più le 2 bell parametriche.

Mentre la rete suona, il progetto avanza una linea alla volta (FDN_THEORY §3): muovere o automatizzare il
decay EQ non concentra più lavoro in un blocco (era 0,66 ms con 16 linee, 1,3 ms con 32).

Ogni linea ha quindi fino a 12 stadi SVF in più (solo quando il decay EQ è attivo: con tutti i
moltiplicatori a ×1 e le bande spente il percorso è esattamente quello della v0.2). Una **guardia di
contrattività** limita il guadagno di loop di ogni linea a 0,9995 (−0,0043 dB per passaggio) su una
griglia densa, così nessun boost porta la rete all'instabilità; i T60 molto lunghi si ottengono con
Freeze. Il display mostra il moltiplicatore **effettivamente** realizzato (§8), quindi un limite della
guardia o la caduta oltre l'ultima banda (sopra 16 kHz la correzione torna verso ×1) sono visibili.

Accuratezza misurata: progetto per linea entro il 3 % del T60 richiesto ai centri delle bande; sul suono
renderizzato, in terzi d'ottava e con modulazione, entro il 4 % (v0.3: fino al 12 % a 8 kHz per la perdita
delle letture modulate; VALIDATION §8). I T30 d'ottava renderizzati non sono un buon metro: in una banda
larga dominano le componenti più lente.

Riferimenti: attenuazione per linea A_dB(ω) = L·γ_dB(ω), γ_dB = −60/(fs·T60) (Jot 1991; Prawda,
Välimäki & Serafin, SMC 2020); EQ grafico per linea (Schlecht & Habets 2017; Prawda, Välimäki &
Schlecht, DAFx-19); filtro a due stadi shelf + ACGE (Välimäki, Prawda & Schlecht, IEEE SPL 2024). Il
decay EQ per linea è vicino a un brevetto attivo (vedi §10). Nessuna correzione tonale di Jot: il decay
EQ cambia solo i tempi ("modo naturale"); la tonalità si regola con l'EQ LATE.

### 5.1 Bande in dB al secondo (v0.5)

*Decay Band Unit* sceglie come lavorano le due bande parametriche. *Multiplier*: moltiplicano il T60 al centro.
*Decay Rate*: aggiungono `r` dB/s alla velocità di decadimento, che al centro vale `60 / T60(f)`:

    scala = b / max(b + r, 1),   b = 60 / T60(f)

L'effetto resta quindi lo stesso in assoluto quando *Decay* cambia; un allungamento si ferma a 1 dB/s (T60 60 s). Stesso
T30 del moltiplicatore con lo stesso valore al centro (1,48 / 4,58 s nell'ottava a 1 kHz). Trascinando la maniglia nel display
EQ si scrive il controllo dell'unità scelta.

## 6. Feedback EQ (`FeedbackEq.h`)

Tre bande parametriche (predefinite: low shelf, bell, high shelf) dentro i loop di delay e ping-pong,
insieme ai filtri low/high cut del feedback già presenti. Ogni ripetizione passa una volta in più dal
filtro, quindi un boost si accumula: il guadagno di picco del loop |EQ·HP·LP| è calcolato su una griglia
di 160 frequenze e poi, dal punto migliore e dai poli di ogni banda, risalendo fino al massimo vero
(`ParametricEqCurve::peak`): un picco può essere molto più stretto della griglia. Fino alla v0.3 mancava
questo passo, e una campana di +24 dB con Q 18 faceva crescere il delay senza limite. Il feedback effettivo
è limitato a `min(feedback, 0,98 / picco)`; sopra 0 dB di picco si aggiunge un margine di min(0,5 dB, picco). Senza boost il limite resta il valore di sempre (0,98). Il bound γ dei
nodi DELAY e PING-PONG nell'analisi del grafo usa lo stesso guadagno di loop (`loopGainBound`).

## 7. Modulation EQ

La profondità di modulazione di chorus e flanger dipende dalla frequenza:

- **Chorus**: crossover Linkwitz-Riley del 4° ordine (LP e HP Butterworth al quadrato: le due bande
  sommano a un passa-tutto, piatto in modulo); sotto il crossover la profondità è scalata da Low Depth.
- **Flanger**: uno split dentro il pettine sposterebbe le notch (rotazione di fase del percorso
  ritardato), quindi il flanger miscela il pettine classico a banda piena con un pettine che lascia i
  bassi senza flanging: Low Depth 100 % = esattamente il flanger della v0.2 (verificato a livello di
  campione), 0 % = bassi fermi.

Controlli: Mod Crossover (50–2000 Hz, predefinito 300 Hz) e Low Depth (0–100 %). Non esiste letteratura
accademica su soglie di udibilità per la profondità di modulazione in funzione della frequenza: i
valori predefiniti seguono la pratica (crossover 120–300 Hz).

## 8. Display unificato (`EqDisplay`)

Il display EQ (scheda **EQ** dell'area di analisi) ha due pannelli con scale e unità proprie, così una
curva di decadimento non viene mai letta come una risposta in frequenza:

- **in alto — risposta in frequenza (dB)** di ingresso (parametrico + grafico), early, late, delay,
  feedback e uscita (parametrico + grafico + low/high cut del bus wet), ognuno nel colore del suo nodo.
  L'EQ selezionato è disegnato pieno con le maniglie delle bande: trascinamento = frequenza/guadagno,
  rotella = Q, doppio clic su un punto vuoto = nuova bell (accende l'EQ), doppio clic su una maniglia =
  spegne la banda. Le bande su Side o Right agiscono su un'altra componente rispetto a quelle su Mid o
  Left: se un EQ ne ha, compaiono come seconda curva tratteggiata.
- **in basso — decay EQ come moltiplicatore di T60** (×0,25 … ×4, scala logaritmica), calcolato dai filtri
  per linea reali della linea rappresentativa (lunghezza media geometrica): rapporto tra il guadagno di
  loop in dB senza e con il decay EQ. I 10 punti grafici e le bande decay sono trascinabili.
- La legenda in alto seleziona l'EQ (e apre la pagina corrispondente del pannello EQ); le risonanze
  trovate dall'analisi della coda ([SMART.md](SMART.md) §6) compaiono come linee tratteggiate numerate
  attraverso i due pannelli.

![Display EQ con la pagina DECAY del pannello](images/ui_decay_eq.png)

Il **pannello EQ** ha una pagina per posizione (INPUT, EARLY, LATE, DELAY, OUTPUT, FEEDBACK, DECAY,
GRAPHIC IN, GRAPHIC OUT, MODULATION, TAIL): righe di banda (on, tipo, frequenza, guadagno, Q, stereo),
cursori verticali per decay ed EQ grafici (gli slot non usati dalla dimensione scelta sono attenuati),
pulsante FLAT. Ogni modifica dal display o dal pannello passa per i parametri (gesture di
automazione incluse).

## 9. Limiti noti e lavoro futuro

- Verifica della dispersione di T60 tra linee corte e lunghe del decadimento a tre bande già in uso.
- Modo "risonante" del feedback EQ (guadagno di loop 1 − ε) e feedback > 100 % solo con saturatore.

## 10. Brevetti (segnalazione, non parere legale)

La ricerca ha segnalato brevetti attivi vicini a due parti di questo sistema: DTS US 10,243,534 B2
(EQ multibanda proporzionale per linea di ritardo con calcolo dei guadagni per inversione di matrice,
fino a ~2036) per il decay EQ, e Texas Instruments US 7,676,048 B2 (EQ grafico in cascata compensato,
fino al 18/11/2028) per l'EQ grafico. Le scelte di pubblicazione su queste parti sono del titolare del
progetto; dettagli nel report di ricerca.
