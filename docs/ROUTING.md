# ZYGOTE REVERB — ZUEIM, matrice di interazione degli effetti

Implementazione: `Source/DSP/Routing/InteractionMatrix.*` (grafo, analisi) e
`Source/DSP/Engine/ZusteEngine.*` (valutazione, Cycle Guard).

## 1. Nodi e archi

Otto nodi d'effetto — EARLY (riflessioni iniziali), TAIL (coda FDN), DELAY, PING-PONG, CHORUS,
FLANGER, DIFFUSER e, dalla v0.2, CONV (convoluzione / ibrido, [CONVOLUTION_ENGINE.md](CONVOLUTION_ENGINE.md))
— più l'ingresso del plug-in e il bus wet. Ogni coppia sorgente → destinazione ha un livello di mandata
`s_ij ∈ [0, 1]` (parametro automatizzabile `snd_<sorgente>_<destinazione>`, sorgente/destinazione
`er late dly pp cho fla dif conv`, più `in` e `out`), escluse le auto-mandate (ogni nodo ha il proprio
feedback interno) e ingresso → uscita (è il controllo Dry): 9 × 9 − 8 − 1 = 72 mandate in tutto (56
nella v0.1; gli ID esistenti non sono cambiati). Ogni nodo si accende/spegne con una dissolvenza di 20 ms; un nodo spento del tutto
viene azzerato a fette ([ARCHITECTURE.md](ARCHITECTURE.md) §2.5), così alla riaccensione riparte dal silenzio.

Il grafo permette percorsi seriali, paralleli, send/return, split, merge, incroci e cicli di feedback.

## 2. Valutazione causale e invariante al blocco

I nodi sono valutati una volta per campione nell'ordine EARLY, TAIL, DELAY, PING-PONG, CHORUS,
FLANGER, DIFFUSER, CONV. Gli archi verso nodi successivi usano l'uscita del campione corrente; gli archi
verso nodi precedenti ("archi di ritorno") quella del campione precedente:

    u_j[n] = s_in,j x[n] + Σ_{i<j} s_ij y_i[n] + g_guard Σ_{i>j} s_ij y_i[n−1].

Un campione di ritardo è inudibile e rende causale ogni grafo; poiché il ritardo è fisso (non legato al
buffer dell'host), l'uscita è identica per qualunque dimensione di blocco — verificato dai test con
blocchi di 1, 512 e lunghezza casuale, con cicli attivi.

## 3. Analisi di stabilità (teorema del piccolo guadagno in forma di rete)

Ogni nodo, da solo, è un sistema stabile con guadagno massimo (su tutte le frequenze) `γ_i`, derivato
dai suoi parametri:

| Nodo | Bound γ |
|---|---|
| EARLY | somma dei moduli dei guadagni delle riflessioni, parte speculare e parte diffusa (*Wall Diffusion*), × livello early |
| TAIL | livello coda / (1 − max_i \|H_i\|) — `‖(I − D(z)A)⁻¹‖ ≤ 1/(1 − max\|g\|)` per A ortogonale |
| DELAY | (1 + Σ livelli dei tap) / (1 − feedback) — percorso di feedback passivo, matrice di cross-feed di norma = feedback |
| PING-PONG | 1 / (1 − feedback) — anello di K stadi con guadagno fb per salto |
| CHORUS | √V / (1 − \|feedback\|) — V voci sommate con 1/√V e pan ≤ 1 |
| FLANGER | (1 + \|mix\|) / (1 − \|feedback\|) |
| DIFFUSER | 1 (passa-tutto) |
| CONV | livello · max(1, width) · (‖H‖∞ stimato + guadagno coda · shelf max / (1 − max\|H_i\|) in modo ibrido) |

In freeze i bound diventano 10⁶ (la rete è quasi priva di perdite). Per CONV, ‖H‖∞ è una **stima
numerica** (griglia FFT ≥ 4× la lunghezza dell'IR più 1 dB di margine; segmenti e disuguaglianza
triangolare oltre 2^19 tap; norma di Frobenius per il true stereo), non un limite analitico come per gli
altri nodi: vedi CONVOLUTION_ENGINE §9. Un'IR di riverbero a energia unitaria ha picchi di ≈ 10 dB,
quindi un ciclo che passa per CONV è garantito solo con mandate basse.

Con `G[j][i] = s_ij γ_i` per gli archi attivi tra nodi che stanno su un ciclo, l'interconnessione è
stabile se il **raggio spettrale** `ρ(G) < 1` (teorema del piccolo guadagno per reti di sistemi stabili;
per la matrice non negativa G, ρ è la radice di Perron). ρ è limitato dall'alto con la formula di
Collatz-Wielandt `ρ = min_{v>0} max_i (G v)_i / v_i`, iterata su `G + I` (stesso autovettore di Perron,
ma matrice primitiva anche per cicli periodici: su un ciclo di due nodi l'iterazione semplice oscilla
per sempre). Ogni vettore positivo dà un limite superiore, quindi il valore riportato non è mai ottimista.
I cicli si trovano con la chiusura transitiva della relazione d'arco.

Il rapporto segue la rete: quando i tempi di decadimento cambiano a suono in corso il progetto dura al più 0,2 s, e il bound della
coda si aggiorna alla fine.

Esiti, mostrati nel display GRAPH:

- **nessun ciclo** — stabile perché ogni nodo è stabile;
- **ciclo, ρ < 1** — stabile garantito, con margine `−20 log10 ρ` dB;
- **ciclo, ρ ≥ 1** — stabilità non garantita (il bound supera l'unità di `20 log10 ρ` dB): il Cycle
  Guard protegge l'uscita.

Il criterio è sufficiente, non necessario: molti cicli "non garantiti" sono di fatto stabili (il bound
della coda in particolare è conservativo; per la rete della v0.6 il suo calcolo è in [RING_THEORY.md](RING_THEORY.md) §6). È una scelta deliberata — meglio dichiarare "non garantito" che
promettere una stabilità non dimostrata. Test: raggi spettrali analitici per cicli di 2 e 3 nodi
(`√(s1γ1 s2γ2)`, `∛(s1 s2 s3)`), classificazione, disattivazione di nodi.

## 4. Cycle Guard e protezione d'uscita

Vedi [MATHEMATICAL_MODEL.md](MATHEMATICAL_MODEL.md) §10. Il Cycle Guard agisce solo sugli archi di
ritorno e solo quando il segnale che circola nei cicli supera +12 dBFS RMS; la protezione d'uscita solo
sopra +6 dBFS di picco. Entrambi sono inattivi (guadagno esattamente 1) nel funzionamento normale e il
loro intervento è sempre visibile. Test: un grafo volutamente instabile (DELAY ↔ TAIL a mandata 1, coda
12 s, livello +12 dB) resta limitato sotto +12 dBFS per 20 s e il guard segnala l'intervento.

## 5. Preset di routing

| Preset | Percorsi principali |
|---|---|
| Classic Serial | input → early → coda (0,15; 0,3 fino alla v0.5), input → coda, early e coda → uscita |
| Parallel Space | input → early, coda, delay, chorus in parallelo |
| Reverb Into Delay | coda → delay (0,6) |
| Delay Into Reverb | delay → coda (0,7) |
| Modulated Reverb | coda → chorus (1,0), early → chorus (0,3) |
| Stereo Feedback | ping-pong → coda (0,3) e coda → ping-pong (0,04): ciclo garantito stabile ai valori di default |
| Diffused Delay | delay → diffusore → uscita, diffusore → coda (0,3) |
| Experimental Network | early → flanger → coda, coda → chorus → delay → coda (0,02): ciclo garantito stabile ai valori di default |
| Convolution Space (v0.2) | input → CONV → uscita |
| Convolution Into Tail (v0.2) | input → CONV → uscita, CONV → coda (0,3), input → coda (0,2), coda → uscita (0,6) |

Un test controlla che ogni preset di routing, con le regolazioni predefinite e con ciascun motore sonoro, sia senza cicli o
garantito stabile con almeno 0,5 dB di margine. È nato da un difetto: dalla v0.4 il limite della coda è più alto (prese multiple)
e *Experimental Network* non era più garantito, benché dichiarato tale; con il motore della v0.5 non lo era nemmeno *Stereo
Feedback*. Le mandate di ritorno sono scese da 0,05 a 0,04 e da 0,04 a 0,02.

## 6. Editor grafico (v0.5)

`RoutingGraphEditor`, vista *GRAPH* del pannello ROUTING. Ingresso a sinistra, uscita a destra, gli otto nodi su due archi; ogni
mandata sopra zero è una curva con la freccia, spessa quanto il livello.

| Gesto | Effetto |
|---|---|
| trascinare da un nodo a un altro | mandata al 100 %; accende il nodo d'arrivo se era spento |
| clic su una curva, poi rotella o trascinamento verticale | livello della mandata |
| doppio clic su una curva | la toglie |
| tasto destro su una curva | 25 / 50 / 75 / 100 %, elimina |
| doppio clic su un nodo | lo accende o lo spegne |

Tutto passa dai parametri: automatizzabile e annullabile (collegare un nodo spento, o caricare un preset di routing, è un solo
passo). Con *Vintage Digital* i limiti dei nodi Early e Tail comprendono quello dei convertitori ([CHARACTER.md](CHARACTER.md)
§2.5).

