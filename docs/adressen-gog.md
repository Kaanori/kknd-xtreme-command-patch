# KKnD Xtreme – Adressen Steam v2.1.2 → GOG (englisch / deutsch)

Stand 05.12.2026. Reine Analyse der Exe-Dateien (objdump + Byte-Muster), **nichts im laufenden Spiel getestet**.

## Wichtigste Erkenntnis vorab

- **GOG-en und GOG-de haben dieselben Adressen.** `.text` ist bis auf 16 Byte identisch, `.data` bis auf 1 Byte
  (`0x46e404`, Netzwerk-Benutzername holen). Der Größenunterschied von 512 Byte steckt nur in `.rsrc`
  (0x59c vs 0x39c). Keine der 16 abweichenden Code-Stellen liegt in einer Funktion, die der Patch benutzt
  (Liste unten). Alle Patch-Funktionen wurden je 0x200 Byte zwischen en und de verglichen: identisch.
- **GOG-en = Original-Exe von OpenKKND.** Alle 22 gemappten Funktionsadressen sind exakt Funktionsanfänge im
  OpenKKND-Dekompilat (z.B. 0x423840 `script_trigger_event`, 0x415AB0 `entity_mode_move_attack`,
  0x4448C0 `entity_mode_4448C0_oiltanker`, 0x40EA20 `boxd_40EA20`), Datennamen passen
  (0x468B5C `single_player_game`, 0x47953C, 0x478AA8 `boxd_stru0_array`, 0x4793F8 `map_width`,
  0x478AAC `map_height`, 0x47A700 `input`, 0x47A5E0 `mouse_input`, 0x47C380 `mapd`, 0x47CAF0 `tasks_evt39030[7]`).
- Steam ist ein **Neu-Build** desselben Quelltexts (andere Registerwahl an einigen Stellen, sonst gleiche Befehle),
  plus `.patch`-Sektion. GOG hat keine `.patch`-Sektion.

## Methode

1. `objdump -h`: Sektionen aller drei Exes gleich groß (`.text` 0x611c0 ab 0x401000, `.data` 0x13400 ab 0x464000),
   nur Steam hat `.patch` (0x482000) und `.rsrc2`.
2. Funktionen: 16–64 Byte ab Steam-Adresse, absolute Adressen (0x400000–0x4b0000) und rel32 von call/jmp/jcc
   maskiert, in GOG-`.text` gesucht → genau 1 Treffer. Danach **ganze Funktion** Befehl für Befehl verglichen
   (alle Zahlen < 0x400000, also alle Struct-Offsets und Konstanten, müssen exakt gleich sein; Adressen werden
   als Paare gesammelt und müssen konsistent sein). „VOLL" = ganze Funktion bis zum nächsten OpenKKND-Funktionsanfang identisch.
3. Daten: jede Steam-Codestelle, die die Datenadresse benutzt, per maskiertem Fenster in GOG gesucht und die
   GOG-Adresse an derselben Stelle abgelesen (Mehrheitsentscheid, Zahl der Stimmen unten), zusätzlich in den VOLL-Funktionen gegengeprüft.

## Tabelle

Konfidenz: **H** = Byte-verifiziert (ganze Funktion bzw. mehrere Codestellen + Gegenprüfung); **M** = verifiziert, aber nur eine Belegart; **N** = nicht verifiziert.

| Name | Steam | GOG-en | GOG-de | Beleg | Konf. |
|---|---|---|---|---|---|
| tick_fn | 0x40e970 | 0x40ea20 | 0x40ea20 | Bytes `ff 05 3c 95 47 00 c3` in beiden; VOLL; einziger Aufrufer `call` bei 0x42372d (Missionsschleife), keine abs. Referenz | H |
| tick | 0x4794ec | 0x47953c | 0x47953c | aus tick_fn; boxd_init 0x40e6e0 setzt 0 (VOLL) | H |
| trigger | 0x423750 | 0x423840 | 0x423840 | VOLL (52 Befehle), OpenKKND `script_trigger_event` | H |
| trigger_check | 0x42375c | 0x42384c | 0x42384c | = trigger+0x0C wie Steam, Bytes `83 7e 18 01` (cmp [esi+0x18],1) in beiden | H |
| solo | 0x468b10 | 0x468b5c | 0x468b5c | 45/45 Stimmen; GAME_Main, entity_attack (VOLL), UNIT_InitTasks; OpenKKND `single_player_game` | H |
| ich (eigene Seite) | 0x46e8d0 | 0x470508 | 0x470508 | 136/136 Stimmen; in Tanker-Modi 0x4446b0/0x444b40 (VOLL), entity_list_create, UNIT_InitTasks. **Achtung: Versatz +0x1c38, nicht -0x50** | H |
| bild_ms | 0x4780b0 | 0x478100 | 0x478100 | set_fps 0x40d580 VOLL (`1000/ecx`), Bildbegrenzer 0x40d5a0 | H |
| (Zielzeit, Doku) | 0x4780b4 | 0x478104 | 0x478104 | Bildbegrenzer 0x40d5a0 | H |
| bild_h | 0x478a38 | 0x478a88 | 0x478a88 | 26/26 Stimmen; Cursor-Code 0x42bc3e (mit Maus-y verrechnet) | H |
| bild_b | 0x478a3c | 0x478a8c | 0x478a8c | 32/32 Stimmen; 0x42646d `and ecx,0xffffff` identisch zu Steam 0x42638d | H |
| karte | 0x478a58 | 0x478aa8 | 0x478aa8 | boxd_init 0x40e6e0 + 0x4181b0 VOLL; OpenKKND `_478AA8_boxd_stru0_array` | H |
| breite | 0x4793a8 | 0x4793f8 | 0x4793f8 | 78 Stimmen (2 Fehlstimmen = Nachbarbefehl mit Höhe); boxd_check/boxd_init VOLL; OpenKKND `map_width` | H |
| hoehe | 0x478a5c | 0x478aac | 0x478aac | 35 Stimmen; entity_move, boxd_check VOLL; OpenKKND `map_height` | H |
| maske_links | 0x47a548 | 0x47a598 | 0x47a598 | 0x428310 VOLL: `mov [0x47a598],0x10` (rechts 0x47a538=0x20, Mitte 0x47a59c=0x80) | H |
| maus_neu | 0x47a594 | 0x47a5e4 | 0x47a5e4 | Cursor-Kopie 0x428480: 8 dwords 0x47a568→0x47a5e0, +4 = „gerade gedrückt“; 7/7 Stimmen | H |
| maus_x | 0x47a5a0 | 0x47a5f0 | 0x47a5f0 | Kopie +0x10; Cursor-Sprite x = [0x47a5f0]+[0x47c380] bei 0x42bdb8 | H |
| maus_y | 0x47a5a4 | 0x47a5f4 | 0x47a5f4 | Kopie +0x14; Cursor-Sprite y bei 0x42bdd5 (nur 1 Stimme, aber strukturell belegt) | H |
| tasten | 0x47a6b0 | 0x47a700 | 0x47a700 | 0x42b9cd `mov ecx,0x47a700; call 0x41ac30`, danach `test al,0x10` → Strg; OpenKKND `_47A700_input` | H |
| kamera_x | 0x47c330 | 0x47c380 | 0x47c380 | 32 Stimmen; Cursor-Sprite 0x42bdbe | H |
| kamera_y | 0x47c334 | 0x47c384 | 0x47c384 | 30 Stimmen; Cursor-Sprite 0x42bddb | H |
| pause (word) | 0x47c714 | 0x47c764 | 0x47c764 | script_list_update 0x4454a0 VOLL; GAME_Main 0x423708 `mov word [0x47c764],cx`; Strg-Logik 0x42b9d7 | H |
| auswahl | 0x47caa0 | 0x47caf0 | 0x47caf0 | 9/9 Stimmen; UNIT_InitTasks 0x449670 (`[edi*4+0x47caf0]`, `[task+0x3c]=Sel`); OpenKKND `_47CAF0_tasks_evt39030[7]` | H |
| allianz | 0x47d878 | 0x47d8c8 | 0x47d8c8 | is_enemy 0x44ce00 VOLL, entity_attack VOLL | H |
| ent_kopf | 0x47d958 | 0x47d9a8 | 0x47d9a8 | entity_find_by_id 0x44ca30 VOLL, entity_list_create (Einhängen vorne) | H |
| im_bau | 0x402ac0 | 0x402ab0 | 0x402ab0 | VOLL; Prüffunktion 0x402ac0 vergleicht mit 0x402ab0; OpenKKND `entity_mode_402AB0` | H |
| m_fahren | 0x4159f0 | 0x415ab0 | 0x415ab0 | VOLL inkl. Sprungtabelle (0x415d10, alle 6 Einträge +0xC0); entity_move setzt mode=0x415ab0 | H |
| m_blockiert | 0x417e90 | 0x417f50 | 0x417f50 | VOLL (`jmp 0x415ab0`); 0x417e60 (Warten, +0x2A2) VOLL | H |
| m_schlange | 0x4192d0 | 0x419390 | 0x419390 | VOLL; 0x4192f0 setzt mode 0x419390 | H |
| m_zum_turm | 0x4448e0 | 0x4448c0 | 0x4448c0 | VOLL | H |
| m_zum_kw | 0x4447e0 | 0x4447c0 | 0x4447c0 | VOLL | H |
| a_turm | 0x444650 | 0x444630 | 0x444630 | VOLL; Zwilling von a_kw, unterschieden über Folgemodus (→0x4446b0) und mode_arrive in 0x4448c0 | H |
| a_kw | 0x4449f0 | 0x4449d0 | 0x4449d0 | VOLL; Folgemodus 0x444a40; mode_arrive in 0x4447c0 | H |
| m_laden | 0x4446d0 | 0x4446b0 | 0x4446b0 | VOLL | H |
| m_kw_2 | 0x444a60 | 0x444a40 | 0x444a40 | VOLL (→0x444b40) | H |
| m_kw_3 | 0x444b60 | 0x444b40 | 0x444b40 | VOLL (→0x444ab0) | H |
| m_kw_4 | 0x444ad0 | 0x444ab0 | 0x444ab0 | VOLL (→0x4448c0) | H |
| m_kein_turm | 0x444510 | 0x4444f0 | 0x4444f0 | VOLL | H |
| m_kein_kw | 0x4445b0 | 0x444590 | 0x444590 | VOLL | H |

### Beobachtete Fahrmodi (nur Doku)

| Steam | GOG (en=de) | OpenKKND-Name | Konf. |
|---|---|---|---|
| 0x4166d0 | 0x416790 | entity_mode_416790_vehicle_move | H (VOLL) |
| 0x4159a0 | 0x415a60 | entity_mode_415A60_vehicle_rotate | H (VOLL) |
| 0x4180f0 | 0x4181b0 | entity_mode_4181B0 | H (VOLL) |
| 0x4172a0 | 0x417360 | entity_mode_417360_infantry | H (VOLL) |

### Weitere nützliche Entsprechungen (alle H, VOLL oder mehrfach belegt)

| Zweck | Steam | GOG |
|---|---|---|
| GAME_Main / Aufruf tick_fn | 0x423380 / 0x42364c | 0x423460 / 0x42372d |
| script_list_update | 0x4454c0 | 0x4454a0 |
| Alternative Hook 0x44c4c0 | 0x44c4c0 | 0x44c4b0 |
| set_fps / Bildbegrenzer | 0x40d4d0 / 0x40d4f0 | 0x40d580 / 0x40d5a0 |
| UnitStat-Tabelle (Basis, Stride 0x64, 89 Einträge) | 0x46f2a8 | **0x470ee0** |
| Handler-Tabelle (352 Einträge, Spielstand) | 0x465040 | **0x465088** (gleiche Indizes für alle Modi oben) |
| Pendel-Prüfung order 7 (`83 f8 07 74 7b 83 f8 03 74 76`) | 0x415b3e | 0x415bfe |
| is_enemy / entity_move / entity_attack | 0x44ce10 / 0x41a1b0 / 0x419e40 | 0x44ce00 / 0x41a270 / 0x419f00 |
| spawn_unit / entity_list_create / find_by_id | 0x44c920 / 0x44c6c0 / 0x44ca40 | 0x44c910 / 0x44c6b0 / 0x44ca30 |
| Rundruf 0x4237d0 / Gebäudewahl 0x444c00 | 0x4237d0 / 0x444c00 | 0x4238c0 / 0x444be0 |
| boxd_check / boxd_init / Nachbar-Offsets | 0x40e9a0 / 0x40e630 / 0x478b98 | 0x40ea50 / 0x40e6e0 / 0x478be8 |
| Befehls-Handler evt39030 | 0x448f40 | 0x448f30 |
| Strg/Alt-Modus (0x1d/0x38) / Cursor* / SP-Befehlsslot | 0x47a6ac / 0x47a69c / 0x47ca90 | 0x47a6fc / 0x47a6ec / 0x47cae0 |

## Struct-Offsets, Events, Zeitbasis (GOG geprüft)

Alle in VOLL-Funktionen literal identisch, also **unverändert gültig** [H]:
- **Entity:** +0x0C Script, +0x10 unit_id, +0x14 side, +0x18 stats (= 0x470ee0 + id*0x64), +0x20 State, +0x40 mode,
  +0x48 mode_arrive, +0x5C sprite, +0x64/+0x74 Andock-/Ausgangspunkt {+4,+8}, +0x8C destroyed, +0xDC order,
  +0xE0/+0xEC Ziel/Ziel-id, +0xFC/+0x100 Bewegungsziel, +0x130 entity_id, +0x294+side Gruppe (0x42a0f4),
  +0x2A2 Blockadezähler (0x417e60). Größe 0x2B8, Listenkopf 0x47d9a8 (entity_list_create, find_by_id).
- **Sprite:** +0x10/+0x14 x/y, +0x7C Entity*, +0x88 dirty (Cursor-Code 0x42bdb2–0x42bde8).
- **UnitStat:** Stride 0x64, 89 Einträge; +0x24 Reichweite und +0x4C Größenklasse für alle 89 Einträge **wertgleich** mit Steam.
  Abweichend (Balance-Änderungen von Steam): Mobile Base 40/41 +0x0C Kosten (GOG 300 / Steam 2000) und +0x60,
  Gebäude 48–64 +0x34..+0x40. Für den Patch egal.
- **Script:** +0x14 Schlafzähler, +0x18 Typ, +0x34 Handler, +0x3C param (script_list_update, trigger, entity_list_create, UNIT_InitTasks).
- **Auswahl:** `Script* t = ((Script**)0x47caf0)[side]`, `Sel = t+0x3C`; Sel +0 Listenkopf, +0x0C Pool, +0x10 Frei,
  +0x14 Task, +0x18 side, +0x1C, +0x20, +0x28; Knoten {next, prev, Script*} (UNIT_InitTasks 0x449670, evt39030 0x448f30 bis 0x449582 identisch).
- **Kartenfeld:** 24 Byte (boxd_init/boxd_check VOLL).
- **TankerState / Gebäude-State:** alle Tanker-Modi VOLL → +0x04/+0x08/+0x0C/+0x10/+0x14/+0x18 bzw. +0x18/+0x1C unverändert.
- **Events:** 0x5F4 (0x4491a7) und 0x5F3 (0x4491f1) in 0x448f30; Infanterie-Handler 0x419830 ruft 0x41a270/0x419f00.
- **Zeitbasis:** beide GOG rufen set_fps mit `ecx=0x3c` (60) bei 0x41b20f → 16 ms wie Steam.
- **Tick-Reihenfolge:** Missionsschleife 0x4236f4–0x423788 ruft je Durchlauf genau einmal 0x427580, 0x427020,
  0x41aae0 (Tastatur), 0x4284a0 (Maus), 0x43a370, 0x408930, **0x40ea20 (tick_fn)**, 0x44c4b0, **0x4454a0 (script_list_update)**,
  0x4393f0, 0x43b770, 0x40d5a0 – gleiche Reihenfolge wie Steam. tick_fn wird sonst nirgends gerufen.
- **Tasten:** Tabelle (Index, Maske, VK) 0x4659b8/0x465e80 in en und de identisch zu Steam: 0x10 = VK 0x11 (Strg),
  0x20 Alt, 0x40 Shift usw. Strg-Modus 0x47a6fc = 0x1d, Alt 0x38, 0 bei Pause (0x42b9d7–0x42ba0e, gleiche Logik wie Steam 0x42b98a).

## Unterschiede / Risiken

1. **Datenversatz ist nicht einheitlich.** Die meisten Daten liegen bei Steam −0x50, aber `ich` (+0x1c38),
   UnitStat (+0x1c38), `solo` (+0x4c), Handler-Tabelle (+0x48) nicht. Keine Adresse durch pauschales Verschieben ableiten.
2. **Steam-.patch-Eigenheiten fehlen in GOG** (betrifft Verhalten, nicht Adressen):
   - Maus: Steam setzt die Cursor-Kopie auf −65536, wenn die Maus außerhalb des Fensters ist (.patch 0x49aa21).
     GOG behält die letzte Position → die DLL bekommt außerhalb des Fensters veraltete Koordinaten.
   - Tastatur: Steam liest Tasten über eine .patch-Hülle (0x49a840), GOG direkt per `GetAsyncKeyState`; beide
     nur bei `GetActiveWindow()==Hauptfenster`. Bit-Belegung gleich.
   - entity_list_create: Steam liest die Seite als vorzeichenbehaftetes **word**, GOG (Original) als **dword**
     (`mov eax,[[sprite+0x70]+0x18]`). Das Spiel vergleicht selbst ebenfalls mit dword → für den Patch gleichwertig,
     theoretisch könnten bei GOG obere Bits gesetzt sein [N, nicht beobachtet].
   - UNIT_InitTasks, GAME_Main, Cursor-Verarbeitung, Tastatur-/Maus-Update sind in Steam per .patch umgeleitet; der
     Patch hakt dort aber nicht ein. Die Teile, die der Patch nutzt (Strg-Logik, Auswahl-Aufbau, Missionsschleife), sind gleich.
3. **GOG-en ≠ GOG-de in 5 Stellen** (keine betrifft den Patch): en hat im Bildbegrenzer 0x40d5d7 das `Sleep` durch
   Busy-Wait ersetzt (100 % CPU-Kern, gleiche 16 ms), 0x43b777 einen Sprung entfernt, 0x43d270/0x43d430
   (Seriell/Modem-Menü) auf `ret` gesetzt. **0x445177: Standard-Coroutine-Stack en 0x1000 Byte, de nur 0x800 Byte**
   (Steam 0x1000). Wer jemals Haken in Cursor-/Skriptfunktionen setzt (laufen auf Coroutine-Stacks), muss in GOG-de mit
   2 KiB Stack rechnen. Der Tick-Haken läuft auf dem Haupt-Stack → nicht betroffen.
4. **DLL-Laden:** GOG hat keine `.patch`-Sektion. Wie die DLL in GOG geladen wird (Proxy-DLL o.ä.), ist nicht Teil
   dieser Prüfung [N].
5. Nichts davon im Spiel getestet. Erster Test: Tick-Haken setzen, `[0x47953c]` und `[0x470508]` mitloggen.
