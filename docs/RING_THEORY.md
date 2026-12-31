# ZYGOTE REVERB — Anello di strati passa-tutto (la coda della v0.6)

> Dalla v0.7 il motore *Current* usa la coda tessuta ([WEAVE_THEORY.md](WEAVE_THEORY.md)). Questo anello suona in **Classic 0.6**, con *Shimmer* o
> *Decay Slopes* accesi e nella coda ibrida della convoluzione. Dove questo documento dice *Current* si intende la v0.6.

Implementazione: `Source/DSP/Reverb/Ring/RingNetwork.{h,cpp}` (rete), `Source/DSP/Reverb/LateNetwork.{h,cpp}` (scelta fra anello e
FDN dei motori *Classic*), `Source/DSP/Reverb/FDN/DecayFilters.{h,cpp}` (progetto del decadimento, comune alle due reti),
`Source/DSP/Engine/AlgorithmModels.cpp` (`RingTable`: lunghezze per modello). La rete della v0.5 e delle versioni prima è in
[FDN_THEORY.md](FDN_THEORY.md).

Fonti: Schroeder 1962 (passa-tutto); Gerzon 1976 (reti unitarie); Dattorro 1997 (serbatoio ad anello); Schlecht & Habets 2015
(matrici tempo-varianti) e 2017; Golay 1961 (serie complementari); Heldmann & Schlecht 2021 (eccitazione dei modi e colore, DAFx); Abel & Huang 2006 (densità d'eco).
Nessun algoritmo commerciale è stato copiato: struttura, prese, legge del decadimento e transizioni sono derivate qui.

## 1. Che cosa restava da migliorare

La v0.5 aveva tolto il suono metallico di stanze e plate portando la densità modale a 1,3 modi per hertz. La dispersione spettrale
della coda restava però a 5,8–6,5 dB contro i 5,5 del rumore, e aggiungere modi rendeva poco. Il motivo non è *quanti* modi ci sono, ma
*quanto diversamente suonano*.

In una rete con una sola matrice `A` e ritardi `m_i` il modo `k` (autovettore `v_k` di `A D(ω_k)`, unitaria) entra nella risposta con

    ρ_k = (cᴴ v_k)(v_kᴴ b) / (v_kᴴ diag(m) v_k)

cioè il prodotto di **due** proiezioni quasi casuali, ingresso e uscita. Due gaussiane complesse moltiplicate hanno code più pesanti di una:
pochi modi spiccano su tutti gli altri. Calcolato sugli autovettori (32 linee, 1,3 s, 469 modi fra 500 e 620 Hz):

| Struttura | Modi per hertz | Dispersione dell'eccitazione | Modo più forte, sulla media |
|---|---|---|---|
| Una matrice, 32 linee (v0.5, semplificata) | 1,3 | 8,0 dB (due proiezioni: 7,9 in teoria) | +10,9 dB |
| Anello, 16 linee, la sola catena | 3,2 | **0,97 dB** | +2,0 dB |
| Anello, 16 linee, con ingresso e prese d'uscita | 3,2 | 6,9 dB | +8,8 dB (con segni casuali +10,4) |

## 2. Struttura

Le linee sono raccolte in **strati** di due corsie; gli strati formano una catena chiusa:

    y_i[n] = H_i( x_i[n − m_i(n)] )                              ritardo frazionario modulato, filtro della linea

    ⎡ z_i ⎤   ⎡ g_i   t_i ⎤ ⎡ y_i              ⎤
    ⎢     ⎥ = ⎢           ⎥ ⎢                  ⎥                t_i = √(1 − g_i²)     passa-tutto a traliccio
    ⎣ v_i ⎦   ⎣ t_i  −g_i ⎦ ⎣ a_i * v_i[n − q_i] ⎦

    x_{2k+2} = (z_{2k} + z_{2k+1}) / √2 ,   x_{2k+3} = (z_{2k} − z_{2k+1}) / √2      le due corsie si mescolano
    l'ultimo strato alimenta il primo; ingresso sinistro nella corsia 0 del primo, destro nella corsia 1

8, 16 o 32 linee, cioè 4, 8 o 16 strati. Il traliccio normalizzato è una matrice ortogonale a ogni campione, qualunque sia il
coefficiente e anche mentre cambia: l'energia di uscita e memoria è quella di ingresso e memoria. Segni casuali (`flip`, `s`) scelti dal seme
del modello distinguono gli strati.

### 2.1 Perché i modi suonano uguali

Senza perdite il giro completo è una matrice 2×2 parauntaria `U(ω)`. I modi sono le frequenze in cui una delle sue due autofasi passa per
zero, e il residuo vale `1/τ_k`, con `τ_k` il **ritardo di gruppo dell'intero giro** visto dall'autovettore. Il ritardo di gruppo di
un passa-tutto oscilla fra `q(1−g)/(1+g)` e `q(1+g)/(1−g)` (deviazione `q·√(2g²/(1−g²))`), ma gli strati sono molti, con periodi
diversi, e si sommano: la somma varia pochissimo. Da qui lo 0,97 dB della tabella. Le prese d'uscita rimettono una proiezione; con i segni
complementari del §4.2 i modi più forti restano più bassi, e la coda finisce per essere **più uniforme di un rumore gaussiano**.

### 2.2 Perché la coda non si ripete

In una FDN dopo il passaggio più corto il segnale è di nuovo in ogni linea. Qui niente torna nel punto in cui è entrato prima
d'aver attraversato tutta la catena (0,7–2,7 s di ritardi secondo il modello, in ogni corsia).

### 2.3 Ordine degli strati

Lunghezze crescenti in modo geometrico, dal primo strato (3–14 ms) a 300 ms al massimo; i passa-tutto crescono allo stesso modo (fino a
160 ms). L'ingresso entra dal lato corto: la densità d'eco sale in pochi millisecondi, mentre gli strati lunghi dietro danno la densità
modale. La FDN doveva scegliere fra le due cose.

Le lunghezze sono quelle del modello, **qualunque sia il tempo di decadimento**: muovere *Decay* non cambia nessun ritardo (nella v0.5 linee e
scattering scattavano a gradini).

## 3. Decadimento

Uno strato deve perdere `60 (m_i + q_i) / (fs · T60(f))` dB per passaggio. Nella FDN basta il filtro della linea. Qui no: se la memoria
del passa-tutto non perde nulla, la sua coda di echi decade più lentamente del resto e la risposta non è più quella di un passa-tutto; se
perde solo a banda larga, il difetto resta negli acuti smorzati. (Misurato con *High Decay* 0,55: dispersione 5,6–5,9 dB, ripetizione
0,07–0,10.) Perciò la perdita è **divisa**:

- **memoria** `a_i`: un guadagno e un biquad (due shelving del primo ordine sui due incroci), la perdita dovuta a `q_i` campioni;
- **linea** `H_i`: tutto il resto, col progetto della v0.5 (guadagno, due shelving, dieci bell d'ottava, due bande parametriche).

Visto lungo il decadimento il passa-tutto resta passa-tutto in ogni banda, quindi ciò che è smorzato svanisce con la stessa regolarità di
ciò che non lo è.

**Decay EQ.** La memoria segue la curva a tre bande: i suoi tre tempi sono quelli del decadimento equalizzato (media logaritmica su tre
ottave ai bassi, medi e acuti). Il filtro della linea parte dagli stessi tre tempi, così ai suoi bell resta poco da fare. Tre regole:

1. la perdita della linea non è mai negativa: dove una banda è allungata molto, tutta la memoria perde meno (al più il 70 % della perdita
   dell'intero strato in quella banda);
2. dove una banda stretta è accorciata più di quanto le tre bande sappiano fare, il coefficiente `g_i` scende finché gli echi del
   passa-tutto muoiono in tempo: `g_i · |a_i(f)| ≤ 10^(−3 q_i / (fs T60(f)))`;
3. le prese nella memoria compensano la quota che questa deve ancora togliere al centro dello spettro, mai più di +2 dB.

Decadimento misurato per ottava con quattro curve di decay EQ: §8.

**Pendenze.** Con *Double* e *Triple* le linee si dividono in due o tre catene chiuse che non si scambiano energia, ciascuna col suo
T60 e il suo livello, tutte con lunghezze da tutto l'intervallo (almeno 16 linee).

## 4. Prese d'uscita

Escono solo prese *dentro* linee e memorie: 64 con 8 linee, 96 con 16, 128 con 32. Tre idee.

### 4.1 Quadratura nel tempo

Ogni sezione (linea più memoria) ha n = 2, 4 o 8 prese per corsia a passi quasi uguali, ciascuna con peso `√` del tempo che rappresenta. L'energia
esce a ritmo costante fin dal primo passaggio, quindi il decadimento è esponenziale **dal primo campione**, e l'energia della coda è proporzionale a T60
entro 0,2 dB da 0,15 a 8 s. Le prese raddoppiano dove ciascuna starebbe per il tempo più lungo; i primi 100 ms ne ricevono di più (peso
`1 + 5 e^(−t/0,1 s)`). Dove il decadimento è così breve che l'energia di un passo sta tutta al suo inizio, le prese si spostano indietro.

Le due corsie di uno strato durano quasi lo stesso tempo (12 % di scarto: a parità esatta gli impulsi ritardati coinciderebbero e, mescolati, uscirebbero
da una corsia sola).

### 4.2 Segni complementari (Golay)

Due prese sulla stessa linea sentono lo stesso suono due volte: un pettine. Con segni casuali i pettini si sommano come rumore, ed è il limite di ogni
coda a prese multiple. Qui i segni delle due corsie sono una **coppia di Golay** (1961) `A`, `B`:

    |A(ω)|² + |B(ω)|² = 2n        a ogni frequenza

cioè le autocorrelazioni delle due serie sono opposte a ogni distanza. Le corsie portano segnali incorrelati di pari potenza: ciò che due prese di una
corsia hanno in comune, le prese dell'altra lo tolgono. La costruzione ricorsiva vale per **ritardi qualunque** a ogni livello,

    A ← A + z^(−D) B ,    B ← A − z^(−D) B

quindi i passi possono essere irregolari (±12 %) senza perdere la proprietà, e nessun periodo spicca. Il guadagno che un modo può ricevere da uno strato
ha un tetto, `2n (|v₀|² + |v₁|²)`, che con segni casuali non c'è.

- **Risultato, in media su 24 semi**: dispersione 5,17–5,20 dB contro 5,52 con prese e segni casuali e 5,54 del rumore dello stesso colore; picchi
  7,1–7,3 dB contro 8,1; ripetizione a tono tolto pari a quella del rumore. Meno prese di prima (96 invece di 112).
- **Stereo**: l'altro canale usa gli stessi posti con le due serie scambiate e lette al contrario. Per una coppia di Golay `a_j a_{n−1−j} b_j b_{n−1−j} = −1`:
  a ogni passo il prodotto dei segni sinistro × destro è opposto nelle due corsie, quindi i canali sono scorrelati **in ogni istante**, non solo in
  media (correlazione efficace a finestre di 10 ms: 0,05, come due rumori).

Le prese leggono la memoria `v` del passa-tutto così com'è. Leggere il segnale *prima* del passa-tutto sarebbe più bianco, ma conterebbe due volte la
parte che ne è già uscita (`g²`): provato, il livello ondeggiava di 0,25–0,30 dB invece di 0,17–0,19 (rumore ideale 0,14).

### 4.3 Il tono di ogni presa

A una presa il suono arriva fino a 300 ms dopo l'ultimo filtro. Il guadagno della presa toglie il decadimento dei medi dovuto a quel tempo; acuti e bassi,
che decadono con altri tempi, resterebbero fermi fino al filtro in fondo alla linea e poi scenderebbero di colpo: con *High Decay* basso, gradini di
molti dB. Le prese sono quindi divise per età in cinque gruppi (k-means pesato con la loro energia): il primo esce com'è, gli altri attraverso i due
shelving della loro età media. Costo: otto biquad.

Regolarità del livello per ottava (deviazione a passi di 20 ms attorno al proprio decadimento, sola coda, Hall):

| Ottava | 500 Hz | 1 kHz | 2 kHz | 4 kHz | 8 kHz |
|---|---|---|---|---|---|
| Rumore ideale | 1,15 | 0,82 | 0,58 | 0,41 | 0,29 dB |
| v0.6, 16 linee | 1,01 | 0,74 | 0,55 | 0,43 | 0,29 dB |
| v0.6, 8 linee | 1,04 | 0,81 | 0,55 | 0,49 | 0,37 dB |

Prima di aggiungere il tono, con 8 linee l'ottava degli 8 kHz arrivava a 1,05 dB.

### 4.4 Livello

I pesi sono scalati al livello della v0.5 (media 0 dB, casi singoli entro ±0,8 dB fra 250 Hz e 4 kHz per T60 da 0,5 a 4 s), quindi i preset tengono il
loro equilibrio e il livello non dipende dal numero di linee. La scala non dipende dal T60: nelle versioni prima le linee si allungavano per i
decadimenti lunghi e il livello scendeva (4 dB in *Plate* a 10 s); qui accorciare il decadimento a suono in corso non alza mai la coda.

## 5. Diffusione d'ingresso e riflessioni

Prima dell'anello otto passa-tutto brevi per canale (1,2–3 ms in tutto, coefficiente fino a 0,86 con *Diffusion* 100 %). Dalla v0.6
**perdono anche loro** ciò che il decadimento chiede nel loro tempo: senza, la coda porta la loro impronta (ripetizione 0,04 invece di
0,02). L'energia che tolgono, `Π (g² + (1−g²)² a² / (1 − g² a²))`, è restituita dal livello della rete: conta sotto il mezzo secondo (4 dB a 0,1 s).
I segni dei coefficienti sono diversi nei due canali.

Le pareti delle prime riflessioni ora diffondono (*Wall Diffusion* 100 % di fabbrica): 8 stadi, 2,0 ms, coefficiente 0,78, segni diversi fra
i canali. Metà della quota di riflessioni che entrava nella coda (`snd_er_late` 30 → 15 %): era quella a ripetersi. Le sessioni e i preset
di prima tengono i loro valori.

## 6. Stabilità

Traliccio, mescolamento, rotazione (*Motion*) e letture hanno norma ≤ 1; il filtro della linea e quello della memoria hanno guadagno < 1 a
ogni frequenza (`maxLoopGain`, limitato a 0,9995). Ogni elemento dell'anello è quindi una contrazione, e così il loro prodotto:

- **per ogni regolazione** i poli stanno dentro il cerchio unitario;
- **limite del guadagno** ingresso-uscita (usato dall'analisi del grafo e dal *Cycle Guard*): il guadagno di uno strato è
  `σ_k ≤ max_i |H_i| (|a_i| + g_i)/(1 + |a_i| g_i)`, un giro moltiplica al più per `Λ = Π σ_k`, quindi ciò che entra nel primo strato è al
  più `1/(1 − Λ)` volte l'ingresso; da lì si sommano le prese, separate fra somma e differenza dei canali. Un test confronta il limite con la
  risposta misurata.

### 6.1 Cambiare a suono in corso

Qualunque cosa cambi (lunghezze, filtri, prese, coefficienti, profondità), la rete costruisce una **seconda configurazione completa** che legge
le stesse memorie, e passa dall'una all'altra in 30 ms (100 ms se cambia il numero di linee). La media pesata di due contrazioni è una contrazione.
Il percorso è `softStep(t) = t⁴ (35 − 84t + 70t² − 20t³)`, con tre derivate continue: lo spettro di un gradino così
smussato cade di 30 dB per ottava, contro i 18 dello smoothstep usato fino alla v0.5.

Due errori trovati dai test con cambi casuali, e la regola che ne è uscita:

- i filtri nuovi **ereditavano lo stato dei vecchi**. Uno stato lasciato da una banda alzata di 48 dB, letto da un filtro diverso, vale
  molta più energia di quanta ne sia entrata: con cambi continui l'energia cresceva senza limite. Un filtro che parte **da zero** restituisce
  al più ciò che riceve; il suo attacco cade dove la dissolvenza ha ancora peso nullo;
- le prese compensavano la quota della memoria senza limite (fino a +75 dB con bande molto allungate): ora al più +2 dB, e gli shelving dei gruppi
  (§4.3), dove alzano, usano l'età minima del gruppo: nessuna presa restituisce più del dovuto.

Nelle memorie un decadimento sotto 10 ms (decadimento minimo × pendenza × decay EQ) vale 10 ms: accanto a una banda più lunga uno shelving dovrebbe alzare di
migliaia di dB, e il suo coefficiente diventa infinito (trovato da una revisione, con il suo test).

Le linee tolte tengono il loro suono finché dura la dissolvenza, poi le loro memorie sono azzerate a fette, prima di essere riusate.

## 7. Freeze, Shimmer, modulazione

- **Freeze**: filtri e memorie vanno al guadagno `1 − 10⁻⁶` in 60 ms, le prese smettono di togliere il decadimento: nei primi due secondi il
  livello resta entro 1 dB da quello che suonava (v0.5: fino a −3,5 dB con code corte). *Infinite* ha il regolatore d'energia della v0.4, ora
  campione per campione; *Near-Infinite* decade in 90 s.
- **Modulation**: un LFO casuale liscio per linea, comune alle due configurazioni; velocità che scivola quando cambia. Strati meno numerosi e
  più lunghi delle linee v0.5, quindi profondità scalata di `(passaggio nuovo / vecchio)^0,35`: la larghezza di un tono nella coda è rimasta quella.
- **Motion**: ruota le due corsie di ogni strato l'una contro l'altra. Matrice ortogonale tempo-variante, nessun ritardo cambia: nessun Doppler.
- **Shimmer**: la seconda corsia di uno strato sì e uno no passa per il traspositore; ritardo e perdita media entrano nel progetto dello strato.

## 8. Misure

Le tabelle complete sono in [VALIDATION.md](VALIDATION.md) §10. In breve, sulla sola coda, qualità *Standard*:

| Modello, dimensione, T60 | Dispersione | Picco 99,9 % | Ripetizione | Densità 0,9 | EDT/T60 | T30/T60 |
|---|---|---|---|---|---|---|
| Room 25 %, 1 s | 5,81 → 5,20 dB | 9,1 → 7,0 dB | 0,038 → 0,049 | 7 → 4 ms | 1,02 → 1,00 | 0,996 → 0,994 |
| Room 50 %, 2 s | 6,29 → 5,44 dB | 10,7 → 7,8 dB | 0,043 → 0,032 | 4 → 4 ms | 1,01 → 1,01 | 0,997 → 0,998 |
| Chamber 50 %, 2 s | 6,18 → 5,41 dB | 10,3 → 7,6 dB | 0,030 → 0,027 | 9 → 5 ms | 0,99 → 1,01 | 1,004 → 0,994 |
| Hall 50 %, 2 s | 6,24 → 5,25 dB | 10,3 → 7,4 dB | 0,049 → 0,031 | 10 → 5 ms | 1,00 → 1,01 | 1,002 → 0,998 |
| Hall 75 %, 4 s | 6,46 → 5,39 dB | 10,7 → 8,0 dB | 0,025 → 0,026 | 10 → 4 ms | 1,01 → 1,00 | 1,001 → 0,999 |
| Cathedral 50 %, 5 s | 6,34 → 5,51 dB | 10,8 → 8,3 dB | 0,037 → 0,024 | 16 → 9 ms | 1,00 → 1,00 | 1,002 → 1,000 |
| Plate 25 %, 1 s | 5,92 → 5,17 dB | 9,0 → 7,0 dB | 0,037 → 0,060 | 8 → 4 ms | 1,01 → 0,99 | 0,995 → 1,003 |
| Plate 50 %, 2 s | 6,23 → 5,42 dB | 10,1 → 7,6 dB | 0,037 → 0,029 | 7 → 4 ms | 1,00 → 1,00 | 1,001 → 0,999 |
| Ambience 25 %, 0.5 s | 6,11 → 5,43 dB | 9,6 → 7,0 dB | 0,080 → 0,051 | 6 → 4 ms | 1,00 → 0,99 | 1,002 → 1,002 |
| Ambience 50 %, 1 s | 5,79 → 5,24 dB | 9,2 → 7,0 dB | 0,038 → 0,043 | 7 → 8 ms | 1,02 → 1,01 | 0,999 → 1,003 |

Decadimento per ottava con il decay EQ (pendenza fra −5 e −30 dB, filtri d'ottava del 12º ordine; con curve che cambiano da un'ottava
all'altra anche il filtro di misura mescola le bande vicine, allo stesso modo nei due motori):

| Curva | | 63 | 125 | 250 | 500 | 1000 | 2000 | 4000 | 8000 | 16000 Hz |
|---|---|---|---|---|---|---|---|---|---|---|
| in discesa | richiesto | 2,00 | 2,40 | 2,80 | 2,40 | 2,00 | 1,60 | 1,00 | 0,60 | 0,50 |
|  | v0.5 | 2,00 | 2,47 | 2,63 | 2,44 | 2,02 | 1,58 | 1,08 | 0,65 | 0,90 |
|  | v0.6 | 1,91 | 2,45 | 2,74 | 2,43 | 2,03 | 1,60 | 1,08 | 0,64 | 0,53 |
| alternata | richiesto | 1,20 | 2,00 | 1,20 | 2,00 | 1,20 | 2,00 | 1,20 | 2,00 | 1,20 |
|  | v0.5 | 1,31 | 1,88 | 1,38 | 1,87 | 1,37 | 1,82 | 1,35 | 1,86 | 1,45 |
|  | v0.6 | 1,29 | 1,78 | 1,38 | 1,90 | 1,37 | 1,86 | 1,35 | 1,87 | 1,40 |
| una corta | richiesto | 2,00 | 2,00 | 2,00 | 2,00 | 0,60 | 2,00 | 2,00 | 2,00 | 2,00 |
|  | v0.5 | 1,96 | 2,03 | 2,01 | 2,11 | 0,78 | 2,15 | 2,01 | 2,00 | 2,00 |
|  | v0.6 | 1,84 | 1,95 | 2,04 | 2,03 | 0,82 | 2,09 | 2,02 | 1,99 | 1,98 |
| una lunga | richiesto | 1,00 | 1,00 | 1,00 | 1,00 | 4,00 | 1,00 | 1,00 | 1,00 | 1,00 |
|  | v0.5 | 1,11 | 0,99 | 1,04 | 1,36 | 3,50 | 1,24 | 1,01 | 1,01 | 1,02 |
|  | v0.6 | 0,99 | 1,01 | 1,05 | 1,45 | 3,65 | 1,32 | 1,04 | 1,01 | 1,01 |

**Semi.** Segni, posti delle prese e ritardi dei passa-tutto vengono da un seme per modello. La qualità varia poco da un seme all'altro (dispersione
media ± 0,04 dB): quelli di fabbrica sono i migliori di 200 su 18 regolazioni (tempi, dimensioni, con e senza modulazione). La scelta vale qualche
centesimo di dB; il salto dalla v0.5 è della struttura.

**Costo**, contato e non misurato: operazioni vettoriali per campione circa 490 con 16 linee, contro circa 900 della v0.5 di base (che alzava
da sola le linee a 32). *High* (32 linee) è alla pari con la v0.5.

## 9. Limiti

- Con 8 linee (*Eco*) la dispersione sale di 0,1–0,2 dB e le ottave acute sono un po' meno regolari (tabella del §4.3).
- Nei decadimenti attorno al secondo la ripetizione a tono tolto resta di poco sopra quella del rumore (0,047 contro 0,041 in *Room*): un giro della
  catena dura quanto la finestra di misura.
- Il decay EQ stretto in una sola ottava è tolto dal filtro in fondo alla linea; il tono delle prese segue solo la curva a tre bande.
- Nessun test d'ascolto formale: i numeri dicono quanto la coda somiglia a un rumore che decade, non quanto piaccia.

## 10. Verifiche automatiche

`RingNetworkTests`: dispersione, ripetizione, densità ed EDT contro soglie, per ogni modello; decadimento per banda, con pendenze e con decay EQ;
livello contro la v0.5; limite del guadagno contro la risposta; scorrelazione dei canali; coda congelata senza perdite, anche con *Motion*;
*Infinite* a livello costante; shimmer; ogni regolazione che salta, senza click; rete cambiata in corsa identica a una nuova; linee che tornano
senza vecchio suono; campioni uguali per ogni divisione in blocchi e dopo ogni reset; cambi casuali di tutto senza crescita d'energia né
allocazioni; kernel ortogonale e identico al bit fra SSE2 e AVX2; passaggio fra anello e rete *Classic*.
`SmoothChangeTests`: ogni parametro del motore con un tono, contro la stessa regolazione a riposo.
