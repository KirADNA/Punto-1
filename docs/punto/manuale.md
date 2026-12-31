# PUNTO-1

Manuale del firmware, versione 0.6
{.sotto}

![](img/avvio.png){.copertina}

## Che cos'è

PUNTO-1 è un firmware per il sintetizzatore M-VAVE FM-1. Lo trasforma in uno strumento per comporre con **tre giri di lunghezza diversa** e un batterista che li segue da solo.

Un giro può essere di 7/8, un altro di 5/8, un altro ancora di 4/4. Girano insieme, si allontanano, e a un certo momento ricominciano tutti nello stesso istante. Quel momento si chiama **Il Punto**, e dà il nome allo strumento.

I tasti partono in **quarti di tono**: fra un tasto e il successivo c'è metà semitono. Si può scegliere un'altra scala, diversa per ogni giro.

È ispirato agli **Angine de Poitrine**, ai loro giri sovrapposti, ai tempi dispari e ai quarti di tono. È un omaggio non ufficiale: la band non è coinvolta nel progetto.

PUNTO-1 è una versione modificata di Melodee: i motori sonori sono i suoi, l'interfaccia e il modo di suonare sono nuovi. È un progetto indipendente, non un prodotto ufficiale M-VAVE.

### Le parole di PUNTO-1

| Parola | Significato |
|---|---|
| Giro | Una registrazione che si ripete. Ce ne sono tre: BASS, LEAD e SPEC |
| Il Punto | L'istante in cui tutti i giri ricominciano insieme |
| Klek | Il batterista. Non si programma, ascolta e segue |
| Klekiness | Quanto è scatenato Klek, da 0 a 100 |
| Taglio | Resta solo il primo giro, finché tieni il tasto |
| Storto | Gli accenti di Klek si spostano, la durata resta uguale |
| Mantra | I giri cambiano un poco a ogni ripetizione, poi tornano com'erano |

## I primi due minuti

1. Accendi e premi **HOME**.
2. Premi **SEQ**. Con KNOB 2 scegli quanti tempi ha il giro, con KNOB 3 quanto dura un tempo, con KNOB 4 quante battute.
3. Premi **REC**. Dopo quattro colpi parte la registrazione: suona.
4. Premi di nuovo **REC** quando hai finito. Il giro si ripete e Klek comincia a suonare.
5. Gira **SELECT** sul secondo giro, scegli un numero di tempi diverso e premi **REC**. Lo schermo conta quanto manca alla partenza.
6. Guarda i pallini in alto: quando arrivano in fondo, è il Punto.

![Il conto prima di registrare](img/conto.png) ![Si registra il secondo giro](img/rec.png) ![Il Punto](img/punto.png)

## Lo schermo

![Che cosa si vede](img/icone.png) ![La pagina MIXER](img/mixer.png)

Dall'alto verso il basso:

- **Icone.** La nota e la lettera del blocco che suona, poi quarto di tono, Mantra, Storto e Taglio. Sono gialle quando la funzione è attiva. A destra compaiono gli avvisi.
- **Tempo e stato.** Il tempo del giro scelto (per esempio 7/8 x2) e che cosa sta facendo: FERMO, PLAY, REC, OVERDUB. Nelle pagine EDIT e NOTES c'è il nome della traccia.
- **Pallini del Punto.** Si riempiono fino al Punto. Il numero dice quanti quarti mancano.
- **Le quattro tracce.** Tre giri e Klek, ognuno con i suoi tempi. Un cerchio vuoto vuol dire che la traccia per il momento tace.
- **Nome della pagina.** I pallini a destra dicono quante pagine ha quel tasto e in quale sei.
- **Le quattro manopole.** Che cosa fanno adesso KNOB 1, 2, 3 e 4.

## I tasti

| Tasto | Tocco | Tenuto premuto |
|---|---|---|
| **HOME** | Volumi delle quattro tracce | |
| **SEQ** | Tempo del giro; ancora: NOTES | |
| **GLO** | Impostazioni generali; ancora: aspetto; ancora: crediti | Batteria |
| **EDIT** | Modifica il suono | |
| **FX** | La tastiera diventa effetti; ancora: fine | Effetti finché lo tieni |
| **SAVE** | Pagina SONG, i blocchi del brano | 1 secondo, da fermo: salva tutto |
| **PLAY** | Avvia e ferma | Accende e spegne SONG |
| **REC** | Registra; ancora: smette | 1,5 secondi: cancella il giro. 5 secondi: tutti |
| **ARP** | | Taglio |
| **SEL** | | Un quarto di tono più su |
| **ENV** | Mantra acceso o spento | |
| **LFO** | Storto, uno spostamento a ogni tocco | |
| **OCT− / OCT+** | Ottava della tastiera; insieme: torna a zero | |

Le altre manopole:

- **MASTER** è il volume generale, compreso il click.
- **SELECT** sceglie la traccia: giro 1, 2, 3 o Klek.
- **PRESETS** cambia il suono della traccia scelta.
- **ALGORITHM** regola la Klekiness.

## Registrare un giro {.pagina}

![SEQ: la pagina LOOP](img/loop.png)

Sulla pagina **LOOP** (tasto SEQ) si decide la forma del giro:

| Manopola | Che cosa sceglie |
|---|---|
| KNOB 1 **SCALE** | La scala, finché il giro è vuoto |
| KNOB 2 **BEATS** | Quanti tempi ha una battuta |
| KNOB 3 **VALUE** | Quanto dura un tempo: 1/4, 1/8, 1/16. Solo a giro vuoto |
| KNOB 4 **BARS** | Quante battute: 1, 2, 4 o 8 |

Le battute si scelgono sul primo giro. Per gli altri le calcola lo strumento, in modo che il Punto non sia troppo lontano: per questo compare un lucchetto.

**REC** registra. Da fermo parte dopo quattro colpi; se altri giri suonano, aspetta il momento giusto e lo schermo conta. Il primo passaggio dura quanto hai scelto. Dopo, la registrazione continua e le note nuove si aggiungono (OVERDUB), finché non premi ancora REC o cambi pagina.

**Suonare sopra un giro.** Se suoni la tastiera su una traccia che sta già andando, quel giro tace e ti lascia spazio. Torna dal suo inizio quando smetti.

> La memoria contiene 1024 note in tutto, comuni a tutti i blocchi. Quando è piena compare MEMORY FULL.

### Le scale

Ogni giro ha la sua scala, e ogni tasto è la nota successiva della scala.

| Sullo schermo | Scala |
|---|---|
| 24 | Quarti di tono (quella iniziale) |
| 12 | Semitoni, come un pianoforte |
| MAJ, MIN, HARM | Maggiore, minore, minore armonica |
| DOR, PHRY, MIX | Dorica, frigia, misolidia |
| PEN, MPEN, BLUES | Pentatonica maggiore, pentatonica minore, blues |
| RAST, BAYATI, HIJAZ, SABA, SIKAH | Scale di tradizione araba |
| PELOG, SLEND | Pelog e Slendro, dal gamelan |
| BOHL | Bohlen-Pierce |

Da 24, KNOB 1 verso sinistra porta a 12 e alle scale classiche, verso destra alle altre scale. Le scale classiche partono da Do: per un'altra tonalità usa **KEY** su GLO.

Dopo la registrazione la scala non si cambia più: bisogna prima cancellare il giro. **SEL** tenuto alza di un quarto di tono le note che cominciano mentre lo tieni, suonate da te o dal giro.

## NOTES: nota per nota {.pagina}

![Una nota scelta](img/notes.png) ![Mentre si registra](img/notes-rec.png)

Premi **SEQ** una seconda volta. La pagina mostra il giro una battuta alla volta; la striscia in alto mostra tutte le battute. Le battute più lunghe di 8/4 sono divise in pezzi da 4/4.

| Manopola | Che cosa fa |
|---|---|
| KNOB 1 **STEP** | Va da un punto all'altro e da una nota all'altra |
| KNOB 2 **MOVE** | Sposta la nota prima o dopo |
| KNOB 3 **PITCH** | Cambia nota lungo la scala. Il segno + vuol dire un quarto di tono in più |
| KNOB 4 **LEN** | Cambia la durata. OFF toglie la nota; su un punto vuoto ne crea una |

- Si può modificare anche mentre la musica va, ma non durante la registrazione.
- Finché non tocchi KNOB 1 la vista segue la musica. Per farla seguire di nuovo, premi SEQ due volte.
- Se togli una nota per sbaglio, rialza subito LEN nello stesso punto: torna.
- Per aggiungere una nota a un'altra già presente (un accordo) usa REC.
- Per vedere le note mentre registri, apri NOTES e poi premi REC.
- I colpi di Klek si possono guardare, non modificare.

## Klek {.pagina}

![Klek e la Klekiness](img/klek.png)

Klek entra quando il primo giro è chiuso. Divide la battuta in gruppi di due e di tre: 7/8 diventa 2+2+3. Con due giri o più prepara il Punto e lo segna.

**ALGORITHM** regola la Klekiness. A 0 restano quasi solo le casse; a 50 tiene il tempo in modo semplice; a 100 fa tutto quello che sa fare. Le parti entrano poco alla volta. In un brano ogni blocco parte con la sua Klekiness: la imposti sulla pagina SONG.

Per zittirlo abbassa il suo volume su HOME, KNOB 4.

## Suonare dal vivo

- **Taglio (ARP tenuto).** Resta solo il primo giro. Quando lasci, gli altri rientrano uno alla volta.
- **Storto (LFO).** Ogni tocco sposta gli accenti di Klek dalla battuta seguente: 2+2+3 diventa 3+2+2, poi 2+3+2. Poi si torna dritti.
- **Mantra (ENV).** A ogni ripetizione un giro cambia una piccola cosa: una nota tace, salta d'ottava o si scambia con la vicina. Al Punto torna tutto com'era. Le note registrate non cambiano. Se il Punto è molto vicino, il ritorno arriva dopo circa otto ripetizioni.

### FX: la tastiera diventa effetti

![FX](img/perform.png)

Tocca **FX** per entrare e per uscire, oppure tienilo premuto. Ogni tasto è un effetto su tutto il suono, finché lo tieni; lo schermo dice quale tasto fa cosa.

| Tasti | Effetti, da sinistra a destra |
|---|---|
| Bianchi | LOOP 1/4, 1/8, 1/16, 1/32, STUTTER, REVERSE, STOP, HALF, LOW PASS, HIGH PASS, PHONE, CRUSH, ALIAS, GATE, ECHO, WOBBLE |
| Neri | KILL LOW, KILL MID, KILL HI, REWIND, OCT UP, FLANGE, PAN, FREEZE, 1/8T, MONO, FADE |

Le manopole regolano l'eco (DELAY, REPEATS) e il riverbero (ROOM, TONE).

## Il suono {.pagina}

![SOUND](img/sound.png) ![SHAPE](img/shape.png) ![EFFECTS](img/effects.png)

**PRESETS** cambia il suono della traccia scelta:

| Traccia | Suoni |
|---|---|
| 1 BASS | Tight Bass, Solid Bass, Rubber Bass, Clavinet, Molten, Growl, Shred, Quake |
| 2 LEAD | Elec. Guitar, Dirty Guitar, Synth Lead 1, Dirty Lead, Sync Lead, Theremin, Fuzz, Glitch, Chaos, Leap |
| 3 SPEC | Data Storm, Metal, Noise, Clang, Laser FX, Coin Pluck, Reed Organ, Harpsicrud |
| K KLEK | 808, 909, Analog, SID Digi, CR-78, FM |

**EDIT** lo modifica, una pagina dopo l'altra:

- **SOUND**: quattro comandi propri di quel suono, con un disegno che mostra che cosa cambiano. Klek non ce l'ha.
- **SHAPE**: CUTOFF e RESO per il filtro, ATK e REL per l'attacco e la coda.
- **EFFECTS**: FUZZ, DELAY, REVERB e CHOR per quella traccia.

### SOUND: che cosa fanno le manopole

![Elec. Guitar](img/sound-cz.png) ![Rubber Bass](img/sound-sid.png) ![Tight Bass](img/sound-prophet.png) ![Solid Bass](img/sound-fm.png)

| Suoni | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
|---|---|---|---|---|
| Elec. Guitar, Dirty Guitar, Synth Lead 1, Clang | **BRIGHT** brillantezza | **MOVE** il suono si muove da solo | **DETUNE** una seconda voce scordata | **LEN** durata |
| Rubber Bass, Sync Lead, Data Storm, Laser FX, Coin Pluck | **WAVE** forma: TRI, SAW, PULSE, NOISE | **WIDTH** da nasale a pieno | **RESO** il suono fischia | **DRIVE** distorsione |
| Tight Bass, Dirty Lead, Reed Organ, Harpsicrud | **WIDTH A** da nasale a pieno, primo oscillatore | **WIDTH B** lo stesso, secondo oscillatore | **MIX** più l'uno o più l'altro | **TUNE** altezza del secondo |
| Solid Bass, Clavinet | **FEED** più ruvido | **DEPTH** più metallico | **RATIO** da caldo a campana | **DETUNE** più largo |

I suoni da Molten a Quake, da Theremin a Leap, Metal e Noise hanno i loro quattro comandi. Su Glitch, **SHAKE** sceglie quanti passi dello schema saltano d'ottava o si spezzano: a 0 la nota resta ferma.

Se il nome di una manopola è spento, su quel suono non fa niente. Per esempio WIDTH funziona solo con WAVE su PULSE.

## GLO: impostazioni generali

![GLOBAL](img/global.png) ![LOOK](img/look.png)

| Pagina GLOBAL | Che cosa fa |
|---|---|
| KNOB 1 **QUANT** | Mette a tempo i tre giri: OFF, 1/16, 1/8 e le terzine 1/16T e 1/8T |
| KNOB 2 **SWING** | Quanto dondola il ritmo, da 0 a 100 |
| KNOB 3 **KEY** | La tonalità di giri e tastiera: una nota, da G a F#. C è quella di partenza |
| KNOB 4 **BPM** | La velocità |

QUANT cambia solo quello che senti: le note restano registrate come le hai suonate, e con OFF tornano al loro posto.

| Pagina LOOK | Che cosa fa |
|---|---|
| KNOB 1 **THEME** | I colori dello schermo |
| KNOB 2 **TOY** | Un segreto. Sta a te trovare dove si nasconde |
| KNOB 3 **LIGHTS** | OFF tutte spente, ACTIVE tastiera e tasti attivi, ON tutte accese |

**GLO tenuto** mostra la batteria, da BATTERY 0/3 a 3/3, oppure USB POWER.

### I temi

![GOLD](img/tema-gold.png) ![VAPOR](img/tema-vapor.png) ![LAVA](img/tema-lava.png)
![ABYSS](img/tema-abyss.png) ![POCKET](img/tema-pocket.png) ![PAPER](img/tema-paper.png)

## SONG: un brano a blocchi {.pagina}

![Un blocco nuovo](img/song-nuovo.png) ![Due blocchi](img/song.png)

Un brano ha fino a otto blocchi, da A a H. Ogni blocco ha i suoi tre giri con lunghezze e scale, il suo Storto e la sua Klekiness. Suoni, volumi, effetti e BPM sono comuni a tutti.

| Manopola | Che cosa fa |
|---|---|
| KNOB 1 **BLOCK** | Sceglie il blocco; l'ultimo, **+**, ne crea uno nuovo |
| KNOB 2 **PUNTI** | Quanti Punti dura il blocco. Mentre giri, i secondi compaiono in alto a destra |
| KNOB 3 **KLEK** | La Klekiness con cui parte il blocco, da 0 a 100 |
| KNOB 3 **FROM** | Solo su **+**: blocco vuoto o copia |
| KNOB 4 **ACTIVE** | Se SONG lo suona o lo salta |

- **Creare**: vai su **+** e premi SAVE.
- **Cambiare blocco**: da fermo si apre subito. Mentre suona, SAVE lo lancia al prossimo Punto; premendo ancora si annulla.
- **Far scorrere il brano**: tieni **PLAY**. La nota in alto diventa gialla e i blocchi passano da soli, poi si ricomincia dal primo. La musica non si interrompe.

**ALGORITHM** cambia la Klekiness solo dal vivo: quando entra un altro blocco, vale il livello di quel blocco. Se lo stesso blocco si ripete, resta quella che hai dal vivo. Una copia prende il livello del blocco copiato, un blocco vuoto parte da 50.

Un blocco non si può eliminare: si può svuotare (REC tenuto 5 secondi) o disattivare con KNOB 4. Un blocco vuoto non si può lanciare mentre la musica va.

## Una tastiera MIDI {.pagina}

Collega l'uscita MIDI della tastiera all'ingresso MIDI dell'FM-1.

- **Tasti**: suonano la traccia scelta con **SELECT**, nella scala del giro, e si registrano. Va bene qualunque canale, tranne il 10.
- **Pad**: sul canale 10 suonano sempre Klek. Lui si ferma mentre suoni e rientra da solo alla battuta successiva. I pad non si registrano.
- **Manopole**: otto, dal CC 21 al CC 28, su qualunque canale.

| CC | Manopola dell'FM-1 |
|---|---|
| 21 | MASTER |
| 22 | SELECT |
| 23 | PRESETS |
| 24 | ALGORITHM |
| 25, 26, 27, 28 | KNOB 1, 2, 3, 4 |

KNOB 1–4 seguono la pagina aperta, come quelle vere. Il primo tocco non cambia niente: da lì il valore si muove con la manopola e arriva agli estremi insieme a lei. Il MASTER del synth resta il volume massimo: da qui si può solo abbassare.

### Launchkey Mini MK4

1. In Novation Components importa **PUNTO-1-Launchkey-Mini-MK4.syx** come Custom Mode per le manopole e mandalo alla tastiera.
2. Sulla tastiera scegli quel Custom Mode per le manopole e la modalità **Drum** per i pad.

## Salvare {.pagina}

Ferma la musica e tieni **SAVE** per un secondo: si salvano blocchi, suoni e impostazioni. Al prossimo avvio ritrovi tutto. La memoria di salvataggio è una sola: ogni volta sostituisce quella di prima.

## Installare e recuperare

1. **Fai un backup** del tuo FM-1 prima di installare.
2. Carica la batteria e collega il synth con un cavo USB per dati.
3. Installa il file **PUNTO-1-v0.6.fwsc** con il tuo programma di aggiornamento, per esempio FM-SWITCH. Il programma può chiamarlo FM-1_900, come Melodee.
4. Non staccare il cavo e non spegnere finché non ha finito.

> **Se qualcosa va storto:** spegni, tieni premuto **OCT−** da solo e riaccendi. Il synth entra in modalità aggiornamento e puoi installare di nuovo un firmware.

PUNTO-1 è distribuito senza garanzia: lo installi sotto la tua responsabilità.

## Changelog

### 0.6

- Tutti i suoni di BASS, LEAD e SPEC hanno la pagina SOUND, con quattro comandi e un disegno.
- Elec. Guitar e Dirty Guitar si fermano quando lasci il tasto.
- Glitch va a tempo con i BPM.
- Nuovi in SPEC: Clang, Laser FX, Coin Pluck. Busted Dusted, Static e Void restano solo nella musica già salvata.
- KEY è una nota.

### 0.5.2

- Una tastiera MIDI suona la traccia scelta con SELECT, i suoi pad suonano Klek.
- Le otto manopole di un controller MIDI comandano quelle dell'FM-1.
- Un layout pronto per Novation Launchkey Mini MK4.

### 0.5.1

- Nove scale classiche, oltre a quelle microtonali.
- Ogni blocco del brano ha la sua Klekiness, su KNOB 3 della pagina SONG.
- I secondi del blocco si leggono in alto a destra.

### 0.5

- Nuova pagina NOTES: il giro nota per nota, anche mentre suona.
- Le note si vedono mentre si registrano.
- Due note uguali nello stesso punto suonano una volta sola.
- Più contrasto nei temi VAPOR, LAVA, ABYSS, POCKET e PAPER.

### 0.4.2

- QUANT: quantizzazione solo in ascolto, con le terzine.
- LIGHTS passa sulla pagina LOOK.

### 0.4.1

- Dopo la prima prova sul synth: luci OFF, ACTIVE e ON.
- Il click segue il volume MASTER.
- REC continua finché non si preme ancora o si cambia pagina.
- EDIT mostra numero e nome della traccia.

### 0.4

- SONG: fino a otto blocchi, lanciati sul Punto o in automatico.
- Nuova riga di icone, con la lettera del blocco.
- Sei difetti corretti.

### 0.3

- Una scala per ogni giro, quarti di tono in partenza.
- Ogni pagina ha un nome.

### 0.2

- GLO tenuto mostra la batteria.
- Avviso MEMORY FULL e nove correzioni.

### 0.1

- Prima versione: tre giri, il Punto, Klek, Taglio, Storto, Mantra, FX e sei temi.

## Crediti {.pagina}

**PUNTO-1** · by Kir. Licenza GPL-3.0-only, senza garanzia.

PUNTO-1 è un **Melodee 1.6.1** modificato. © 2026 Kerem Kilic, Ellic Studio, GPL-3.0. github.com/keremimo/melodee

Melodee è a sua volta un **Felucca** modificato. Leo Kuroshita (@kurogedelic), Hügelton Instruments, GPL-3.0. github.com/hugelton/Felucca

| Parte | Autori e licenza |
|---|---|
| H1 (Molten, Theremin, Void e gli altri) | Jake Handy, MIT |
| OPTIMIST, BLE MIDI | w0ts e collaboratori, GPL-3.0-only |
| CrispyZebra, forme d'onda | Leo Kuroshita, GPL-3.0 |
| Klattsch, voce | Tony Gies, MIT |
| DaisySP | Electrosmith, Emilie Gillet, MIT |
| uPD933, CZ | Devin Acker, BSD-3-Clause |
| Dexed e msfa, FM | Pascal Gauthier, GPL-3.0; Google Inc., Apache-2.0 |
| reSID | Dag Lem, GPL-2.0-or-later |
| Rings | Emilie Gillet, MIT |
| Rubik, il carattere | The Rubik Project Authors, SIL OFL 1.1 |
| VSCO-2 CE e VCSL, campioni | Versilian Studios, CC0 1.0 |

Ricerca sulla voce: Dennis H. Klatt (1980); Hillenbrand, Getty, Clark e Wheeler (1995).

L'elenco è anche sullo strumento, al terzo tocco di GLO. M-VAVE e FM-1 sono marchi dei rispettivi proprietari.
