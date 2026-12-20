# ZYGOTE REVERB — Rete a ritardi retroazionati (FDN)

Implementazione: `Source/DSP/Reverb/FDN/`. Fonti: Jot & Chaigne 1991; Rocchesso & Smith 1997;
Schlecht & Habets 2016/2017 (arXiv 1606.07729) e 2020 (arXiv 1912.08888); J.O. Smith, *Physical Audio
Signal Processing* (CCRMA). Sintesi e riferimenti completi in [RESEARCH.md](RESEARCH.md).

## 1. Struttura

Vedi [MATHEMATICAL_MODEL.md](MATHEMATICAL_MODEL.md) §4. Da 4 a 32 linee (potenza di due), lette con
interpolazione Hermite, filtrate dal proprio filtro di attenuazione, mescolate da una matrice ortogonale
e reiniettate insieme all'ingresso. L'uscita è presa dopo i filtri di attenuazione.

## 2. Matrici di feedback

- **Hadamard** (default): `A = H_N/√N`, applicata con le farfalle di Walsh-Hadamard (N log₂N somme).
  Ogni uscita dipende da tutti gli ingressi con lo stesso peso: mescolamento massimo per passaggio.
- **Householder**: `A = I − (2/N) 1 1ᵀ`, 2N operazioni, mescolamento più debole per N grandi.

Entrambe sono ortogonali, quindi `‖A x‖ = ‖x‖`: la rete senza filtri di attenuazione è priva di perdite
(*lossless*) e il decadimento dipende solo dai filtri. Schlecht & Habets mostrano che la condizione
generale di losslessness per ogni scelta dei ritardi è che la matrice sia *unilossless*; le matrici
ortogonali lo sono. I test verificano la conservazione della norma (errore < 10⁻¹² relativo) e
l'ortogonalità delle righe usate per i vettori d'ingresso/uscita.

Vettori d'ingresso e d'uscita: il canale sinistro entra nelle linee pari, il destro nelle dispari, con i
segni di due righe di Hadamard (energia unitaria per canale); le uscite L e R usano due righe ortogonali,
così nel campo diffuso i due canali sono scorrelati.

## 3. Decadimento dipendente dalla frequenza

Filtro di attenuazione della linea `i`: `H_i = g_i · LS_i · HS_i` (vedi MATHEMATICAL_MODEL §4). Gli
shelf RBJ del 2° ordine con Q = 1/√2 sono monotoni, quindi `|H_i|` sta tra i guadagni DC e Nyquist.
Poiché il guadagno in dB richiesto è proporzionale a `m_i`, tutte le linee hanno la stessa curva T60(f).
La curva disegnata dal display DECAY è calcolata dalla risposta effettiva dei filtri di una linea
rappresentativa (media geometrica delle lunghezze), quindi mostra ciò che viene davvero reso.

Limiti noti (dalla ricerca): con tre bande la precisione tra le bande non è controllata punto per punto;
i lavori pubblicati (EQ grafico per linea, filtri a due stadi) raggiungono la soglia di udibilità del 5 %
solo con progetti più complessi. È la prossima evoluzione di ZAEA (roadmap).

## 4. Progetto dei ritardi

Lunghezze: numeri primi crescenti distribuiti geometricamente tra `m_min` e `m_max` del modello
d'algoritmo, scalati dalla dimensione. Due vincoli dalla letteratura:

- **densità modale** (regola di Schroeder riportata da J.O. Smith): ritardo totale
  `Σ m_i ≥ 0,15 · T60 · fs`. Se non è rispettata il modello raddoppia le linee (fino a 32) e, se serve
  ancora, allunga l'intervallo dei ritardi (fino a 300 ms). Altre fonti (Dattorro, Blesser) citano una
  densità costante di circa 3 modi/Hz: le due formulazioni sono riportate in RESEARCH.md;
- **mutua primalità** delle lunghezze, per evitare periodicità comuni (risonanze metalliche).

## 5. Diffusione

Prima della rete: cascata di 3–8 allpass di Schroeder per canale, con ritardi in rapporti irrazionali
tra loro e coefficiente (0–0,8) controllato da "Diffusion". Aumenta la densità d'eco iniziale senza
cambiare il tempo di decadimento (la risposta in modulo resta piatta).

## 6. Stabilità e cambi di parametro

Con `A` ortogonale (`‖A‖₂ = 1`) e `max_ω |H_i(e^{jω})| < 1` per ogni linea, il guadagno d'anello è una
contrazione e tutti i poli stanno dentro il cerchio unitario. `maxLoopGain()` misura questo massimo su
una griglia logaritmica (20 Hz – Nyquist); i test lo verificano per ogni impostazione casuale applicata
durante 30 s di processing con modulazione. Note:

- il bound di guadagno usato dall'analisi del grafo è `1/(1 − max_i |H_i|)`: il massimo appartiene alla
  linea **più corta** alla T60 di banda più lunga (perde meno per passaggio);
- la modulazione dei ritardi rende il decadimento leggermente impreciso (la letteratura lo documenta);
  le profondità massime per modello (0,25–1,0 ms) restano piccole;
- **freeze**: ingresso sfumato a zero e filtri sostituiti da un guadagno per passaggio di `1 − 10⁻⁶`
  (crossfade 50 ms): la coda si sostiene (60 dB richiedono giorni) restando strettamente contrattiva
  anche con le minime variazioni introdotte dalle letture modulate. Test: nessuna crescita in 20 s.

## 7. Verifiche automatiche

- T30 misurato entro il 5 % del T60 richiesto per 8/16/32 linee e T60 0,8/2,5 s;
- guadagno d'anello < 1 con decadimento a tre bande;
- uscita limitata con parametri casuali durante il funzionamento;
- freeze senza crescita d'energia;
- assenza di allocazioni nel processing e negli aggiornamenti dei filtri.
