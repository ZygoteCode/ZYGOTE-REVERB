# ZYGOTE REVERB — Modelli d'algoritmo

Implementazione: `Source/DSP/Engine/AlgorithmModels.*`. Un modello è una mappatura documentata da pochi
controlli musicali (dimensione, decadimento e rapporti di banda, diffusione, modulazione, forma della
stanza, distanza, larghezza early, densità) alla struttura della rete tardiva e delle riflessioni
iniziali. Non è un preset e non riproduce alcun algoritmo commerciale: i blocchi sono quelli pubblicati
(FDN, allpass, sorgenti immagine) e la combinazione è propria.

## 1. Regole comuni

- **Stanza delle riflessioni**: dimensioni interpolate tra una stanza piccola e una grande del modello
  (dimensione 0–100 %), proporzioni modificate da *Room Shape*
  (`Lx·(0,75 + 0,5 s)`, `Ly·(1,25 − 0,5 s)`, `Lz·(1,15 − 0,3 s)`), ascoltatore a metà larghezza e al 35 %
  della profondità, sorgente davanti a una distanza controllata da *Distance*, microfoni distanziati
  5–100 cm (*Early Width*).
- **Tempo di mixing percettivo** (Lindau, Kosanke & Weinzierl, JAES 2012):
  `t_mp50 = 0,58 √V + 21,2 ms` (V in m³). Finestra delle riflessioni `2 t_mp50` (30–150 ms); la coda
  inizia `t_mp50/2` dopo il pre-delay. Per volumi oltre quelli testati da Lindau (fino a ~8500 m³) il
  valore è un'estrapolazione, segnalata in RESEARCH.md.
- **Rete tardiva**: ritardi primi distribuiti geometricamente tra min e max del modello (interpolati in
  scala geometrica con la dimensione); linee 8/16/32 da *Density*, aumentate finché
  `Σ m_i ≥ 0,15 T60 fs` (regola di Schroeder); a 32 linee l'intervallo viene allungato se serve
  (max 300 ms). Il flag `modalDensityOk` dice se la regola è rispettata.
- **Decadimento**: T60 medio = *Decay*, basse = *Decay × Low Decay*, alte = *Decay × High Decay*.
- **Diffusione**: coefficiente allpass = massimo del modello × *Diffusion*.
- **Modulazione**: profondità = massimo del modello × *Modulation*, frequenza *Mod Rate*; seme fisso per
  modello (modulazione riproducibile).

## 2. Tabella dei modelli

| Modello | Ritardi FDN (dim. 0 → 1) | Stanza early (piccola → grande, m) | β | ordine | diffusione max · stadi | mod. max | livello early |
|---|---|---|---|---|---|---|---|
| Room | 7–28 → 14–55 ms | 3,5×2,8×2,4 → 10×8×3,8 | 0,82 | 3 | 0,72 · 4 | 0,4 ms | 0 dB |
| Chamber | 12–45 → 22–85 ms | 5×3,5×3 → 14×9×6 | 0,88 | 3 | 0,75 · 5 | 0,5 ms | −1 dB |
| Hall | 20–75 → 40–140 ms | 16×11×7 → 45×28×17 | 0,80 | 2 | 0,75 · 6 | 0,8 ms | −2 dB |
| Cathedral | 35–120 → 60–220 ms | 35×18×18 → 90×40×35 | 0,85 | 2 | 0,78 · 6 | 1,0 ms | −3 dB |
| Plate | 4–30 → 7–55 ms | — (nessuna riflessione) | — | — | 0,80 · 8 | 0,25 ms | assenti |
| Ambience | 4–16 → 8–32 ms | 3×2,5×2,3 → 8×6×3 | 0,78 | 3 | 0,60 · 3 | 0,2 ms | +2 dB |

Motivazioni:

- **Plate**: una lastra non ha pareti, quindi niente riflessioni discrete; la ricerca descrive onde
  flessionali dispersive con distribuzione modale quasi uniforme. Il modello usa linee corte e dense e 8
  stadi di diffusione per una crescita d'eco molto rapida. Non è una simulazione fisica della lastra
  (Bilbao): è un'approssimazione percettiva documentata come tale.
- **Chamber**: pareti dure (β alto), riflessioni forti e ravvicinate.
- **Hall / Cathedral**: riflessioni più tarde e rade (ordine 2 su volumi grandi), code lunghe; Cathedral
  passa a 32 linee quando il decadimento lo richiede.
- **Ambience**: spazi molto piccoli in cui dominano le riflessioni.

## 3. Verifiche

- Per ogni modello, dimensione 0/0,5/1 e decadimento 0,4/2/8 s: posizioni interne alla stanza, finestra
  e tempo di mixing coerenti con la formula, intervallo dei ritardi ≤ 300 ms, regola di Schroeder
  rispettata fino a 2 s con 16 linee di partenza.
- Ogni modello rende una coda stabile con T30 entro 0,15 s dal T60 richiesto (1,5 s).
- Le misure complete per modello (T20/T30 per banda, EDT, C50/C80, densità d'eco, correlazione L/R)
  sono nel rapporto di validazione ([VALIDATION.md](VALIDATION.md)).

## 4. Modelli previsti (non ancora implementati)

Spring-inspired, nonlinear, gated, reverse, shimmer, modal: la ricerca segnala brevetti da verificare
per il riverbero modale (US 9,805,704; US 10,019,980) e per alcune simulazioni di molla
(US 8,391,504): nessuno di questi modelli verrà implementato prima di una verifica dei brevetti.
