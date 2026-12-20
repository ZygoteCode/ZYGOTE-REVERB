# ZYGOTE REVERB — Diario di sviluppo

Registro cronologico delle decisioni, dei risultati misurati e dei problemi incontrati. Le voci non
vengono riscritte: le correzioni successive compaiono come nuove voci.

## 2026-12-20 — Avvio del progetto

- Progetto separato da ZYGOTE COMP (repository e cartella propri); dallo stesso sono stati copiati solo
  gli script di build, le opzioni del compilatore e, più avanti, lo stile grafico.
- Licenza: AGPL-3.0-only, come gli altri plug-in ZYGOTE (JUCE usato con l'opzione AGPLv3).
- Dipendenze fissate: JUCE 9.0.7, Catch2 v3.16.1 (copiate dalla cartella External di ZYGOTE COMP, stesse
  versioni scaricate da GitHub).
- **M1 avviata:** sei filoni di ricerca paralleli (acustica e percezione; FDN e riverbero algoritmico;
  convoluzione, IR e ibrido; delay e modulazione; EQ, stabilità del routing, spazialità e funzioni
  intelligenti; lamentele degli utenti, concorrenti e licenze). Le note finiscono in
  `docs/research/research_notes/`, la sintesi in `docs/research/reports/` e poi in `docs/RESEARCH.md`.
- **M2 completata (fondamenta DSP):** FFT complessa e reale radix-2, linee di ritardo a potenza di due con
  letture frazionarie lineare / Hermite cubica / Lagrange di 3° ordine, biquad RBJ in doppia precisione,
  SVF TPT, smoother esponenziale e lineare con atterraggio esatto, generatore xoshiro128** con seme,
  LFO multi-forma con modulazione casuale riproducibile.
- Test: 15 casi, 2 344 721 asserzioni, tutti superati. Riferimenti analitici o algoritmi ingenui
  (DFT O(N²), errore d'interpolazione su sinusoide, guadagni definitori dei filtri, stabilità su griglie di
  parametri, assenza di allocazioni).
- Problema trovato e corretto nel test (non nel filtro): la misura del guadagno a regime col picco dei
  campioni sottostimava di ~0,1 dB a 3 kHz (16 campioni per periodo, il campione massimo non coincide con
  la cresta). Verificato con SciPy che filtro e risposta analitica coincidono; il test ora usa l'RMS su un
  numero intero di periodi.

## 2026-12-20 — Motore completo, plug-in, preset, misure (v0.1.0)

- **M1 chiusa:** sei note di ricerca (in inglese, con etichette di evidenza) e sintesi in italiano in
  `docs/research/reports/` → `docs/RESEARCH.md`.
- **M3/M6/M7:** FDN con matrici ortogonali e decadimento a tre bande; riflessioni iniziali a sorgenti
  immagine; diffusori allpass; delay, ping-pong, chorus, flanger; motore ZUSTE con grafo ZUEIM valutato
  campione per campione e analisi di stabilità del piccolo guadagno; Cycle Guard e protezione d'uscita.
- **Difetti trovati e corretti prima del rilascio:**
  - feedback del chorus: la somma panoramicata di 8 voci supera 1 a bassa frequenza (anello 1,4 a
    fb 0,7) — trovato con l'analisi dei bound, ora si riporta la media delle voci; test dedicato;
  - analisi di stabilità: l'iterazione di potenza semplice non converge sui cicli di due nodi (matrice
    periodica) — ora si itera su G + I; e il `reset()` del motore cancellava il report di stabilità;
  - Cycle Guard: limitare solo gli archi di ritorno lasciava l'uscita a +44 dBFS in un grafo instabile
    estremo — ora monitora anche le uscite dei nodi nel ciclo, più la protezione d'uscita;
  - preset di routing "Experimental": dichiarato "non garantito" dal display GRAPH (ρ = 1,105, il bound
    della coda è dominato dalla linea più corta) — mandata ridotta, ora ρ ≈ 0,88;
  - test del filtro: il picco campionato sottostimava il guadagno a 3 kHz (misura corretta con l'RMS).
- **Plug-in:** VST3 + Standalone, editor nello stile di ZYGOTE COMP, 148 parametri (92 fissi + 56
  mandate) generati da una specifica unica JUCE-free.
- **Preset:** 182 in 15 categorie, generati da una tabella Python validata sulla specifica dei parametri;
  caricati e resi tutti dal test d'integrazione; T30 misurato per ognuno in PRESETS.md.
- **Misure:** T30 entro ±1 % del T60 impostato (2–5 s, tutti i modelli); per banda entro ~5 %; coda
  scorrelata. CPU: prima misura 5,35 % di un core (Hall, 44,1 kHz) → 3,19 % dopo aver portato gli LFO a
  frequenza di controllo (le funzioni trigonometriche per campione dominavano) e saltato lo smoothing
  delle mandate quando fermo.
- **Test:** 50 casi DSP, 5 d'integrazione plug-in, 3 di hosting VST3 reale: tutti superati.
