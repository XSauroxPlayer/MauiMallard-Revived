# Maui Mallard in Cold Shadow Revived

*[Read in English](README.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![La Mojo Mansion senza filtri, a schermo intero a 1920x1440](docs/screenshot-original.png)

**Maui Mallard in Cold Shadow** (Disney Interactive, 1996), il platform per Windows 95, gira su Windows 10 e 11 da
una cartella: schermo intero alla risoluzione del monitor, filtri che smussano la pixel art, musica del CD, niente
installato in Windows.

Il gioco ha bisogno di SciTech WinDirect e di WinG, che il Windows di oggi non fa più funzionare. Questo progetto
gli dà un nuovo `WDIR62F.dll` che contiene WinDirect, WinG e SciTech PM scritti su Direct3D 11: i file del gioco
restano invariati, Windows carica la DLL insieme a loro e il gioco parte come sempre.

## Giocare

Il rilascio contiene solo il port. Il gioco è in vendita su
[GOG](https://www.gog.com/en/game/maui_mallard_in_cold_shadow): serve una tua copia.

1. Installa Maui Mallard in Cold Shadow da GOG.
2. Scarica `MauiMallard-Revived.zip` dalla pagina [Releases](../../releases) ed estrailo.
3. Avvia `Setup-from-GOG.bat`: copia i file del gioco dalla cartella GOG (la trova da solo, o la chiede) in questa
   cartella. La cartella GOG viene solo letta.
4. Avvia `coldshdw.exe` in questa cartella.

Nessuna installazione, nessun diritto di amministratore, niente scritto nel registro, in WIN.INI o nelle cartelle
di Windows. Le opzioni del gioco, le impostazioni del port e il log restano nella cartella del gioco.

| Tasto | Effetto |
| --- | --- |
| F5 o Alt+Invio | schermo intero o finestra (Esc torna alla finestra, come nell'originale) |
| **F6** | filtro successivo: `xbr`, `crt`, `sharp`, `nearest`, `smooth`; la scelta resta salvata |
| Frecce, A S D, Z X, Invio | i tasti del gioco (movimento, attacchi, salto, trasformazione, pausa), si cambiano in Options > Controls |

## Cosa sistema

- **Schermo intero.** Il "Full Screen" del gioco passava alla modalità VGA 13h e scriveva nella memoria video e
  nelle porte VGA, cosa che Windows 10/11 non permettono: andava in crash. Ora è una finestra senza bordi sopra il
  monitor, senza cambiare la modalità video, e il gioco parte così. Alt+Tab torna alla finestra.
- **Risoluzione e filtri.** L'immagine 320x200 è scalata con Direct3D 11 su tutto il monitor, nella forma 4:3 che
  aveva su un monitor dell'epoca. Filtri (F6 durante il gioco):
  - `xbr` (predefinito): i bordi della pixel art sono ricostruiti lungo la loro direzione (regole xBR), così
    diagonali e curve sono lisce mentre colori e dettagli restano quelli originali;
  - `crt`: linee di scansione e griglia di un monitor dell'epoca;
  - `sharp`: pixel quadrati nitidi, senza pixel disuguali a qualunque grandezza; `nearest`; `smooth` (bilineare).
- **WinG.** L'installer GOG copia `WING32.DLL` in `Windows\SysWOW64` come amministratore; il port contiene WinG.
- **Crash ai primi loghi.** Il motore esegue codice di disegno che costruisce in memoria dati; dove il DEP di
  Windows è attivo per tutti i programmi, andava in crash. Il port spegne il DEP solo per il processo del gioco.
- **CPU.** Il gioco aspettava ogni fotogramma girando a vuoto al 100% di un core; ora dorme, circa il 3%, agli
  stessi 65 fotogrammi al secondo.
- **Tastiera.** Il gioco leggeva la tastiera anche con un altro programma davanti, e continuava a giocare; ora i
  tasti contano solo con il gioco in primo piano, e in background va in pausa (`pause_in_background`).
- **Impostazioni e salvaschermo.** Il gioco teneva le opzioni in WIN.INI e spegneva salvaschermo e risparmio
  energetico per tutto il sistema; ora le opzioni vanno nell'ini accanto a lui, e lo schermo resta acceso solo
  mentre il gioco è aperto.
- **Musica del CD** dalle tracce OGG di GOG con un decoder del port (il `winmm.dll` sostitutivo di GOG non serve).
- **Controller.** I controller Xbox e compatibili funzionano come joystick del gioco, croce compresa; Start è la
  pausa.
- DPI aware: nitido con il ridimensionamento dello schermo di Windows.

## Impostazioni

`MauiMallardRevived.ini`, accanto al gioco (aprilo con il Blocco note):

| Sezione | Chiave | Valori (predefinito per primo) | Effetto |
| --- | --- | --- | --- |
| `[display]` | `fullscreen` | `1`, `0` | parte a schermo intero |
| `[display]` | `filter` | `xbr`, `crt`, `sharp`, `nearest`, `smooth` | filtro dell'immagine (F6 lo cambia durante il gioco) |
| `[display]` | `aspect` | `4:3`, `pixel`, `stretch` | forma di un monitor 4:3, pixel quadrati (16:10), o riempie lo schermo |
| `[display]` | `integer_scale` | `0`, `1` | solo multipli interi di 320 pixel |
| `[display]` | `window_scale` | `0`, `1`, `2`... | grandezza della finestra in multipli di 320x240; 0 = la più grande che sta |
| `[display]` | `vsync` | `0`, `1` | aspetta l'aggiornamento del monitor |
| `[display]` | `renderer` | `d3d11`, `gdi` | GDI per sistemi senza Direct3D 11 (solo nearest e smooth) |
| `[game]` | `pause_in_background` | `1`, `0` | il gioco aspetta mentre c'è un altro programma davanti |
| `[input]` | `xinput_gamepad` | `1`, `0` | controller Xbox e compatibili |
| `[audio]` | `music_volume` | `100`, 0-100 | volume della musica del CD |
| `[debug]` | `log_level` | `1`, `0`, `2` | `MauiMallardRevived_log.txt`: 0 niente, 1 avvio e problemi, 2 tutto |

La sezione `[COLDSHDW]` contiene le opzioni del gioco (tasti, suoni, musica), come faceva in WIN.INI.

## Compilare

Servono Visual Studio 2022 con C++ e il Windows SDK (il suo `fxc` compila gli shader), 7-Zip e, per la cartella
del gioco, Python 3 con innoextract. Il gioco non è in questo repository.

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1
```

esegue `build.bat` e scrive `dist\MauiMallard-Revived.zip` (le DLL, le impostazioni, il leggimi e
`Setup-from-GOG.bat`). Per lo sviluppo, `python tools\build.py` crea `game\` dall'installer offline di GOG
(`setup_maui_mallard_in_cold_shadow_*.exe`, in `orig\`) e dai file del port.

| Percorso | Contenuto |
| --- | --- |
| `wrapper\src\` | i sorgenti di `WDIR62F.dll` (C): `main.c` hook, patch e ritmo dei fotogrammi, `windirect.c` schermo intero e VGA, `wing.c` WinG, `present.c` / `present.hlsl` Direct3D 11 e i filtri, `input.c` tastiera e controller, `cdaudio.c` musica del CD |
| `wrapper\src\pmpro.c` | `PMPRO62F.dll`: inoltra SciTech PM a `WDIR62F.dll` |
| `wrapper\MauiMallardRevived.ini` | le impostazioni predefinite |
| `tools\` | `build.py`, `make_dist.ps1`, `Setup-from-GOG.bat`, `run_test.ps1` e `deskrun.c` (test in background), `disasm.py`, script di esportazione Ghidra `ghidra\` |
| `NOTES.md` | come funzionano il gioco e il port, e le scoperte dietro ogni correzione (in inglese) |

## Test

`tools\run_test.ps1` avvia il gioco da `game\` su un desktop nascosto tutto suo, senza audio, con tasti scritti
in anticipo, salva fotogrammi e catture della finestra e stampa il log: intanto il computer resta usabile.
Dall'avvio al primo livello:

```
powershell -ExecutionPolicy Bypass -File tools/run_test.ps1 -Seconds 40 -ShotsEvery 3 -Keys "13:Return;20:Return;24:Return;30:Right/4000"
```

| Variabile | Effetto |
| --- | --- |
| `MMR_TEST_KEYS="<s>:<tasto>[/<ms>];<s>:cmd <id menu>"` | tasti e comandi di menu del test, al posto della tastiera |
| `MMR_SHOTS=s` | salva l'immagine ogni s secondi in `game\shots` |
| `MMR_MUTE=1` | niente audio |
| `MMR_LOG_LEVEL=n` | livello del log, al posto di `[debug] log_level` |

## Licenza

Il codice di questo repository è sotto [licenza MIT](LICENSE). `stb_vorbis.c` è di Sean Barrett (pubblico
dominio o MIT). Maui Mallard in Cold Shadow e i suoi dati appartengono ai rispettivi titolari dei diritti.

## Supporto

Questo progetto è gratuito. Se ti è utile, puoi [offrirmi un caffè su Ko-fi](https://ko-fi.com/xsauroxplayer).
