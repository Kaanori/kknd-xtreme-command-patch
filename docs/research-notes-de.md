# KKnD Xtreme Steam v2.1.2 – Sammelpunkte & Strg-Befehle (Stand 05.12.2026)

- Exe-Kopie: kknd-2.1.2.exe, Ghidra-Projekt ghidra/kknd212 (voll analysiert), Volldump kknd-2.1.2.c, xrefs.sh
- Tastenabfrage FUN_0041aa20: nur wenn GetActiveWindow()==DAT_00479898; Tabelle 0x465970 (idx,mask) + VK bei 0x465e38+idx*4
  Bits: 1 hoch,2 runter,4 links,8 rechts,0x10 Strg,0x20 Alt,0x40 Shift,0x80 Enter,0x100 Tab,0x200 Esc
- Zustand gehalten DAT_00479b08 -> Kopie DAT_00479cd8 -> FUN_0041ab70 -> DAT_0047a6b0 (in FUN_0042b6e0)
- FUN_0042b6e0: Modus _DAT_0047a6ac = 0x1d bei Strg, 0x38 bei Alt (Scancodes), 0 wenn DAT_0047c714!=0; direkt nie gelesen (Xrefs nur WRITE)
- Quellpfade C:\k\Scripts\*.cpp; "out of marshalling nodes" im Exe

## Befunde Agent (05.12.2026)

Konfidenz: **[H]** hoch = im Steam-Exe per Disassembly belegt; **[M]** mittel = Steam-Code passt, Detail aus OpenKKND übernommen;
**[N]** niedrig/ungeprüft. Nichts davon im laufenden Spiel getestet.

### Quellen
- **Wichtigster Fund: `wdigger/OpenKKND`** (geklont nach `OpenKKND/`): Hex-Rays-Dekompilat der *originalen KKnD-Xtreme-Windows-Exe*
  mit echten Namen und Originaladressen (`//----- (0041A270)`). Der Steam-Code ist praktisch derselbe Code, nur verschoben
  (Code meist -0x60..-0xF0, Daten im Bereich 0x47A5xx–0x47CBxx -0x50). Jede Adresse unten ist im Steam-Exe nachgeprüft.
  Einstieg: `OpenKKND/src/Entity.h` (Entity-Struct), `Cursor.cpp/.h` (Maus/Befehle), `kknd.cpp` (script_evt39030_handler,
  spawn_unit, GAME_Main), `Scripts/Infantry.cpp` (EventHandler_Infantry).
- `KKND-Decomp/` (DOS 1997) hilft hier kaum: fast nur Platzhalternamen.
- Das Steam-Exe hat eine eigene Sektion **`.patch` (VA 0x482000–0x4A7C00)** des 2026-Entwicklers: 239 `jmp/call` aus .text
  dorthin (NOP-Blöcke im Originalcode, z.B. 0x42a320–0x42a344, 0x42bb70). Alle unten vorgeschlagenen Hook-Stellen
  geprüft: **keine** davon wird von .patch angesprungen oder überschrieben [H] (Skript patch.py, Ergebnis leer).

### 1. Pro-Frame-Hook (Mission)
- `GAME_Main` = **0x423380**. Missionsschleife 0x4235fb..0x423700 ruft je Durchlauf genau einmal: 0x4274a0, 0x426f40,
  0x41aa20 (Tastatur), 0x428450 (Maus), 0x43a390 (Sound), 0x408880, **0x40e970**, **0x44c4c0**, **0x4454c0 (script_list_update =
  gesamte Spiellogik)**, 0x439420, 0x43b790, 0x40d4f0 [H]. 0x40e970 und 0x44c4c0 stehen NUR in der Missionsschleife
  (Menü-/Briefing-Schleifen rufen sie nicht) [H].
- **Empfehlung: 0x40e970** (einziger Aufrufer `call` bei 0x42364c) [H]. Ganze Funktion:
  `ff 05 ec 94 47 00  inc dword [0x4794ec]` / `c3 ret` → 6 Byte, ein ganzer Befehl. Detour: `E9 rel32 + 90`, die DLL-Funktion
  führt selbst `inc [0x4794ec]` aus und macht dann ihre Arbeit. Konvention: void(void), keine Register-Argumente.
  Läuft nach Maus/Tastatur-Update, vor script_list_update → eigene Befehle wirken im selben Tick. 0x4794ec = Missions-Tickzähler.
- Alternative: 0x44c4c0 (`a1 98 dc 47 00 mov eax,[0x47dc98]`, 5 Byte) [H].
- **Pause:** `word [0x47c714]` != 0 → script_list_update führt nur Skripte mit `script+0x1C & 1` aus (Menü, Cursor), Einheiten
  stehen still (0x4454c0) [H]; gesetzt z.B. von 0x4251d0 (Ingame-Menü) [M]. DLL soll dann nichts tun.
- Einzelspieler-Flag `[0x468b10]` = 1 [H] (Mehrspieler läuft lockstep über Befehlspuffer → DLL nur bei SP aktiv lassen).

### 2. Entity (Einheit/Gebäude)
Liste: **Kopf/Sentinel 0x47d958** (doppelt verkettet, zirkulär; neue Entities vorne) [H] (entity_find_by_id 0x44ca40,
entity_list_create 0x44c6c0). Schleife: `for (e = *(E**)0x47d958; e != (E*)0x47d958; e = e->next)`.
Freiliste 0x47dc14, ID-Zähler 0x47dc74, Größe 0x2B8 (rep stos 0xAE dwords) [H]. Entities werden wiederverwendet →
immer über `entity_id` (+0x130) gegenprüfen; entfernte Entities bekommen id 0 [M].

| Off | Inhalt | Beleg |
|---|---|---|
| +0x00/+0x04 | next/prev | [H] 0x44c871ff |
| +0x0C | Script* (script+0x3C zeigt zurück auf Entity) | [H] 0x44c7f9/0x44c803 |
| +0x10 | unit_id (Index in unit_stats) | [H] 0x44c810, is_enemy 0x44ce10 |
| +0x14 | player_side (0 = neutral, 1..6 Spieler) | [H] entity_move/attack |
| +0x18 | UnitStat* = 0x46f2a8 + id*0x64 | [H] 0x44c81a |
| +0x40 | mode-Funktion (Zustandsautomat; 0x4159f0 = move/attack-Modus) | [H] 0x41a1b0 |
| +0x5C | Sprite* (Position!) | [H] |
| +0x60/+0x64 | stru60; +0x64 → {+4 x_off, +8 y_off} = Ausgangspunkt bei Gebäuden | [H] Spawn-Stellen |
| +0x8C | destroyed (≠0 = tot/stirbt) | [H] 0x419779 |
| +0x90 | hitpoints (max = stats+0x10) | [H] 0x44c82a |
| +0xDC | order: 0 keiner, 1 MOVE, 2 ATTACK, 3 infiltrieren, 5…, 6 Tanker | [H]/[M] |
| +0xE0 / +0xEC | Angriffsziel Entity* / dessen entity_id | [H] |
| +0xFC / +0x100 | Bewegungsziel x/y (<<8, auf Kachel eingerastet) | [H] |
| +0x130 | entity_id | [H] 0x44ca4c |
| +0x294+side | Gruppennummer (Strg+Zahl), byte | [H] 0x42a094 |

Sprite: +0x10 x, +0x14 y (**Pixel <<8**, also 1 px = 0x100, 1 Kachel = 32 px = 0x2000), +0x7C param (nach Erzeugung = Entity*),
+0x88 „dirty“-Flag (Spiel setzt =1 vor jedem Lesen/Schreiben von x/y) [H].
Kartengröße in Kacheln: Breite `[0x4793a8]`, Höhe `[0x478a5c]` [H] (Bereichsprüfung in entity_move).

### 3. Spieler, Feind, Einheitentypen
- **Eigener Spieler: `[0x46e8d0]`** (player_side) [H]. Eigen = `e+0x14 == [0x46e8d0]`.
- **is_enemy = 0x44ce10**, `int __fastcall(int my_side, Entity* e)`: 1 bei Hütte (id 0x44); 0 bei Tech-Bunker (0x43);
  sonst 1 wenn `e->side != 0 && allianz[my_side*7 + e->side] == 0` (Tabelle dword[7][7] bei 0x47d878, ≠0 = verbündet) [H].
  ACHTUNG: entity_attack (0x419e40) bricht die Allianz, wenn man einen Nicht-Feind angreift → nur is_enemy==1 angreifen [H].
- UnitStat-Tabelle **0x46f2a8**, 89 Einträge à 0x64 [H] (Namen per Skript ausgelesen). Felder: +0x08 name, +0x0C cost,
  +0x10 hp, +0x14 speed, +0x18 reload, **+0x24 firing_range (Pixel; Spiel vergleicht mit Länge(dx>>8, dy>>8))** [H Tabelle /
  M Vergleich], +0x30 is_infantry, +0x4C Größenklasse (0x80 klein / 0x1000 XL), +0x50 Seite (1 Surv, 2 Mutant).
  Reichweiten: Rifleman 96, Flamer 80, SWAT 128, RPG/Bazooka 160, Sniper 224, Crazy Harry 192, Bike/Wolf/4x4 128,
  ATV/Monster Truck/Scorpion 160, Anaconda/Mastodon/Beetle 192, Barrage Craft 240, Autocannon 224, Missile Crab 256 …
- IDs (wie OpenKKND `UNIT_ID`, Tabelle bestätigt [H]): 0–20 Infanterie, 21/22 Derrick (mobil), 23/24 Tanker, 25 Convoy,
  26–39 Fahrzeuge/Bestien, 40/41 Mobile Outpost/Clanhall Wagon, 43 Wasp, 44 Bomber, 46/47 Drill Rig, 48/49 Power Station,
  52–57 Türme, 58 Outpost, 59 Clanhall, 60 Machine Shop, 61 Blacksmith, 62 Beast Enclosure, 63 Repair Bay, 64 Menagerie,
  65 Research Lab, 66 Alchemy Hall, 67 Tech Bunker, 68 Hut, 69–72 Mauern, 74–78 21.-Jh.-Einheiten.
- Kampfeinheit (Logik `entity_is_attacker`, OpenKKND Entity.cpp) [M]: beweglich = `id<=39 || id>=74`; Kampf = beweglich und
  NICHT 21..25 (Derrick/Tanker) und NICHT 12/13 (Technician/Mekanik). Für Angriffsbewegung zusätzlich ausnehmen:
  10/11 Saboteur/Vandal, 40/41 Mobile Base, 8/9 El Presidente/King Zog (Missions-VIPs), range 0.

### 4. Auswahl
- **Maßgebliche Auswahl (auf die Befehle wirken):** `Script* t = ((Script**)0x47caa0)[side]` (je Spieler, in SP nur eigener
  Slot ≠ 0), `Sel* s = t->param (+0x3C)` [H] (Anlage 0x449680). Sel: +0x00/+0x04 Listenkopf (zirkulär, leer wenn next==s),
  +0x0C Knotenpool, +0x10 Freiliste, +0x14 owning_task, +0x18 side, +0x1C „gehört dem Spieler“, +0x20 attack_task
  {side, Entity*}, +0x28 move_task {side, x, y}. Knoten: {next, prev, Script* unit} → Entity = `unit->+0x3C` [H] (0x448fd5ff,
  0x449048ff).
- UI-Spiegel im Cursor: `Cursor* c = *(Cursor**)0x47a69c` (liegt auf dem Cursor-Coroutinen-Stack, nur in Mission gültig) [H 0x4289cf].
  Cursor ist selbst Listenkopf {next, prev, Script*}-Knoten der Auswahl; +0x20 Cursor-Grafik, +0x38 eigene Einheiten gewählt,
  +0x40 Infanterie/Fahrzeug gewählt, +0x44 Kampfeinheit gewählt, +0x50/+0x54 gespeicherte Bildschirmpos., +0x68 gewählte bewegliche
  Entity, +0x6C deren Typ (1 Tanker … 9 Kampfinfanterie), **+0x70 Cursor-Sprite in Kartenkoordinaten** [H für 0x20/0x38/0x44/0x50/
  0x70, M für Rest].
- **Produktionsgebäude erkennen:** Auswahl hat genau 1 Knoten, Entity `side == [0x46e8d0]`, `!destroyed`, unit_id ∈
  {58 Outpost, 59 Clanhall, 60 Machine Shop, 61 Blacksmith, 62 Beast Enclosure} [H: eigene PRODUCTION_READY-Handler mit spawn_unit];
  65/66 (Research Lab/Alchemy Hall) laufen über den Standard-Gebäudehandler 0x402f40, der ebenfalls spawnt (Techniker?) [M].

### 5. Befehle (Bewegen / Angreifen)
Weg des Spielers: Klick → Befehl in Warteschlange (`_428940_list_do_stuff` inline; Puffer 0x47a6c4 Kopf, 0x47a6a8 Frei, Vorlage
0x47a6c8 {u8 type, i32 p1, i32 p2, i32 p3}) → Cursor-Skript kopiert pro Tick einen Befehl nach **0x47ca90** (SP) →
`script_evt39030_handler` **0x448f40** verteilt an alle Knoten der Auswahl [H]. Typen: 2 select, 3 deselect, 6 MOVE (p1=x, p2=y),
7 ATTACK (p1=entity_id) [H].
- Klick-Stellen: MOVE in `cursor_unit_move_confirmation` **0x42b1d0** (`__fastcall(Cursor*)`, x/y = `[[c+0x70]+0x10/+0x14]`,
  schreibt type 6 bei 0x42b209); einziger Aufrufer 0x42af08 in `cursor_group_orders` **0x42a040** [H]. ATTACK bei 0x42a3ba
  (Ziel-id aus `[ebp+0x130]`), Bedingung `is_enemy || [0x47a6ac]==0x38 (Alt = Zwangsangriff)` bei 0x42a345–0x42a357 [H].
- Pro Einheit (wie 0x4491a5–0x4491bc / 0x4491f0–0x449207):
  **`script_trigger_event` = 0x423750**, `int __fastcall(Script* sender, int event, void* param, Script* receiver)`, ret 8
  (Stack: [esp+4]=param, [esp+8]=receiver) [H]. Ist `receiver+0x18 == 1` (Funktions-Skript, gilt für alle Einheiten: spawn_unit
  erzeugt mit Typ 1) und `receiver+0x34` ≠ 0, wird der Handler **sofort synchron** aufgerufen, sonst in die Eventliste gehängt [H].
  - MOVE: event **0x5F4 (1524)**, param → `{int side; int x; int y}` (x/y Pixel<<8; side MUSS = entity+0x14 sein, sonst ignoriert).
  - ATTACK: event **0x5F3 (1523)**, param → `{int side; Entity* target}`.
  - sender darf 0 sein (Gegner-KI macht es so, OpenKKND EnemyAI.cpp) [M]. Param sicherheitshalber statisch/je Einheit halten.
  - receiver = `entity+0x0C`.
- Direkt (nur Infanterie-/Fahrzeug-Handler): `entity_move` **0x41a1b0** `void __fastcall(Entity*, MoveTask*)`,
  `entity_attack` **0x419e40** `void __fastcall(Entity*, AttackTask*)` [H]; aufgerufen aus EventHandler 0x419770 (0x5F4→0x41a1b0,
  0x5F3→0x419e40), MobileDerrick 0x406cf6, MobileOutpost 0x42784a, Tanker 0x444e3a [H]. Event-Weg ist vorzuziehen (deckt alle Typen ab).
- Aufrufe aus dem Frame-Hook (außerhalb der Skripte) sollten sicher sein: `0x445390` (yield) wechselt die Coroutine nur bei
  `script+0x18 == 0`; Einheiten-Skripte sind Typ 1 [H]. Im Spiel ungeprüft [N].
- entity_attack setzt order=2, mode=0x4159f0; Ziel ungültig wenn `target->+0x130 != e->+0xEC` [H].

### 6. Produktion / Spawn
- **`spawn_unit` = 0x44c920**, `Sprite* __fastcall(int unit_id, int x, int y, int side)`, ret 8 [H].
  Entry: `56 | 8b f1 | 57 | 6a 00` = 6 Byte ganze Befehle → Detour-tauglich. Gibt nur das Sprite zurück; die Entity entsteht erst,
  wenn dessen Skript läuft (entity_list_create 0x44c6c0: `entity+0x5C = sprite`, `sprite+0x7C = entity`, Entity vorne in Liste) [H].
- Gebäude-Aufrufer (esi = Gebäude-Entity, Spawnpunkt = `b->sprite->x + b->+0x64->+4`, `y + ->+8`) [H]:
  0x401f21 BeastEnclosure-Handler 0x401e70, 0x4025ff Blacksmith 0x402550, 0x403122/0x40317e Standard-Gebäude 0x402f40
  (dort esi überschrieben!), 0x403f38 Clanhall, 0x421ef2 MachineShop, 0x431310 Outpost. Andere Aufrufer: Tanker bei
  Kraftwerk (0x435943..), Gefängnis, Missionsskript, Cheat/MP-Spawn (0x449283, 0x4495a0, 0x4495ce).
- Vorschlag: Detour 0x44c920 → Original rufen → wenn `side==[0x46e8d0]` und ein eigenes Gebäude mit genau diesem Spawnpunkt
  existiert, (Sprite*, Gebäude-id) merken. Im Frame-Hook die Entity mit `+0x5C == Sprite` suchen (oder `sprite+0x7C` lesen, sobald
  es ein Zeiger ist), einen Tick warten (mode gesetzt), dann MOVE zum Sammelpunkt schicken [M, Ablauf ungetestet].
- Alternative: script_trigger_event_group 0x4237d0 schickt bei jeder neuen Entity Event 0x5F1 an Skripttyp 0x9876 [H].

### 7. Maus & Koordinaten
- Roh-Maus (pro Frame in 0x428450 aktualisiert) [H]: 0x47a518 gedrückt, 0x47a51c gerade gedrückt, 0x47a520 gerade losgelassen,
  0x47a528/0x47a52c Bildschirm x/y <<8, 0x47a530/0x47a534 dx/dy. Bitmasken aus Variablen 0x47a548 (=0x10 links), 0x47a4e8
  (=0x20 rechts), 0x47a54c (=0x80 Mitte), gesetzt in 0x4282c0 [H]; .patch liest sie (0x4984c7, 0x499841) – evtl. Tastentausch [N].
- Cursor-Kopie (Cursor-Skript, je Tick): **0x47a590** gedrückt, 0x47a594 gerade gedrückt, 0x47a598 losgelassen, **0x47a5a0/0x47a5a4
  Bildschirm x/y <<8** [H]; `cursor_check_click` 0x429be0 prüft `[0x47a594] & 0x10` [H].
- **Kamera: 0x47c330 / 0x47c334** (Pixel<<8) [H]. **Mauspos. auf Karte = [0x47c330]+[0x47a5a0], [0x47c334]+[0x47a5a4]** =
  genau das, was das Spiel ins Cursor-Sprite schreibt (0x42bb86–0x42bbac) und als MOVE-Ziel nimmt (0x42b1e7) [H].
  Beim Rechts-Ziehen (Scrollen) nimmt das Spiel stattdessen Cursor+0x50/+0x54 → am sichersten das Cursor-Sprite `[[c+0x70]+0x10]` lesen.
  0x477848/0x47784c (und 0x477840/44) = Scroll-Deltas, keine Position [H].
- Tastatur: 0x47a6b0 Masken (Bits wie oben), 0x47a6c0 wndproc-Taste; Modus 0x47a6ac (0x1d Strg / 0x38 Alt) wird gelesen
  in 0x42a061 (Strg+Zahl) und 0x42a350 (Alt-Zwangsangriff) [H].

### 8. „marshalling nodes“
- In OpenKKND gehören sie zur Gegner-KI (stru24 je KI-Spieler, Liste bei +0x60, nur KI von Evolved-Mission 8, Handler orig. 0x42D6B0) –
  Sammelpunkt für KI-Angriffswellen, **kein** Spieler-Wegpunkt [M].
- Im Steam-Exe liegt der String bei 0x468a80, wird aber **nirgends referenziert** (Byte-Suche über ganze Datei) [H] – Code entfernt
  oder anders gebaut. „attacker nodes“ (0x464f1c) wird bei 0x408f75 benutzt [H]. Es gibt keinen ungenutzten Sammelpunkt-Mechanismus
  mit fehlender UI; Sammelpunkte und Angriffsbewegung muss die DLL selbst verwalten.

### Hook-Vorschläge für die DLL (alle frei von .patch-Sprüngen [H])
| Zweck | Stelle | Originalbytes |
|---|---|---|
| Tick | 0x40e970 Funktionsanfang | `ff 05 ec 94 47 00` (+`c3`) |
| Sammelpunkt setzen (Gebäude gewählt + Strg+Linksklick auf Boden) | Call-Site **0x42af4a** `e8 71 1a 00 00` → cursor_drag_selection 0x42c9c0 `__fastcall(Cursor*, x, y)` ret 4; x/y = Karte<<8 | – |
| Angriffsbewegung (Strg + Bewegungsklick) | Call-Site **0x42af08** `e8 c3 02 00 00` → 0x42b1d0 `__fastcall(Cursor*)` (oder Entry `53 55 56 57 8b f9`) | – |
| Neue Einheit | 0x44c920 Entry `56 8b f1 57 6a 00` | – |
Strg-Erkennung im Cursor-Kontext: `[0x47a6ac] == 0x1d`. Der Weg 0x42af15–0x42af4a (Drag-Auswahl) wird genommen, wenn keine eigene
Infanterie/kein Fahrzeug gewählt ist und kein Ziel unter dem Cursor liegt → genau der Fall „Gebäude gewählt, Boden geklickt“ [M: Aufruf bei 0x42af4a belegt, Verzweigungsbedingung aus OpenKKND].
Hooks in Cursor-Funktionen laufen in der Cursor-Coroutine: dort nur Zustand merken, Befehle im Tick-Hook geben. Der echte MOVE
aus der Warteschlange kommt 1–2 Ticks später an → Angriffsprüfung erst danach starten, sonst überschreibt er den Angriff [M].

## Befunde Wegfindung (05.12.2026)

Konfidenz wie oben ([H] im Steam-Exe per Disassembly belegt, [M] Steam-Code passt/Detail aus OpenKKND, [N] ungeprüft).
Nichts im laufenden Spiel getestet. Adressversatz hier: Code 0x40Dxxx–0x40Fxxx = Original **-0xB0**, 0x413xxx–0x41Cxxx = **-0xC0**,
0x44Dxxx = +0x10; Daten 0x478xxx/0x479xxx = -0x50.

### 1. Kachel-Array („boxd“) – Gelände + Belegung in EINEM Array
- **Zeiger `[0x478a58]`** (orig. `_478AA8_boxd_stru0_array`), Element **24 Byte (0x18)**, Index **`x + y*[0x4793a8]`**,
  Breite `[0x4793a8]`, Höhe `[0x478a5c]` in Kacheln (1 Kachel = 0x2000). Dazu `[0x478a64]` = Breite<<13, `[0x478fa0]` = Höhe<<13 [H].
  Angelegt per malloc in **boxd_init 0x40e630** (orig 0x40E6E0) bei Missionsstart; freigegeben in 0x40e980 [H].
  boxd_init setzt auch `[0x4794ec]` = 0 (der Tickzähler aus Abschnitt 1 ist der boxd-Zähler) [H].
- Element (struct Tile, 24 Byte) [H für Offsets]:
  | Off | Typ | Bedeutung |
  |---|---|---|
  | +0 | u8 `flags` | Bit0..4 = Belegung der 5 Infanterie-Plätze; **0x20/0x40 = Gelände unpassierbar**; 0x40 auch „Gebäude“ (s.u.); **0x80 = Fahrzeug/Gebäude belegt ganze Kachel** |
  | +1 | u8 `flags2` | Bit0..4 = „Insasse dieses Platzes ist in Bewegung“ (je Platz); **0x40 = Gebäude-Grundfläche begehbar / nicht bebaubar** |
  | +2/+3 | – | ungenutzt |
  | +4..+0x17 | Entity*[5] | Insassen: Infanterie in Platz 0..4; Fahrzeug/Gebäude immer in [0] |
- **Befüllung beim Laden** (0x40e630, Quelle: LVL-Sektion „BOXD“, Funktion 0x41b360 = LVL_FindSection) [H]: Rechtecke mit Typ
  **6 → flags = 0x5F**, **Typ 7 → flags = 0x3F**, **Typ 8 → flags = 0, flags2 = 0x40**. Welcher Typ Wasser und welcher Fels/Klippe ist,
  ist **ungeprüft [N]** – für Bodeneinheiten sind 6 und 7 gleich unpassierbar. Typ 8 = passierbar, aber nicht bebaubar [M].
- Nachbar-Offsets `int[8]` bei **0x478b98** (N, NO, O, SO, S, SW, W, NW = -w, 1-w, 1, w+1, w, w-1, -1, -1-w) [H].
- **Unpassierbar-Regel des Spiels** = `boxd_check` **0x40e9a0** (orig boxd_40EA50),
  `int __fastcall(Entity* e, int map_x, int map_y /*stack*/, Tile* t /*stack*/)`, `ret 8` [H]. Rückgabe:
  - **0** = Gelände unpassierbar bzw. außerhalb der Karte. Bedingung: `(flags & 0x60) && !(flags & 0x80)` [H].
  - **2** = frei (oder eigener Platz, oder – nur schwere Fahrzeuge – nur Feind-Infanterie drauf = überfahrbar).
  - **1** = belegt, mindestens ein Insasse steht still (`(flags ^ flags2) & 0x1F != 0`).
  - **3** = belegt, aber alle Insassen sind in Bewegung (wird gleich frei) [H Formel / M Deutung].
  Unterschieden wird nach **UnitStat+0x4C (Größenklasse)** [H, Tabelle ausgelesen]:
  - **0x200 = Infanterie** (alle 0–20, 84): passt, solange `(flags & 0x1F) != 0x1F` (bis 5 pro Kachel); sonst 1/3.
  - **0x80 = normales Fahrzeug/Bestie** (21–37, 75, 77, 78; auch Gebäude und Wasp/Bomber): jede Belegung (`flags & 0x1F`) blockiert,
    auch eigene/verbündete Infanterie. Ausnahme UnitStat+0x2C ≠ 0 („walzt“: Derrick, Tanker, 30–37, 75/77/78): Kachel nur mit
    **Feind**-Infanterie gilt als frei, beim Betreten werden die Feinde per Event 0x5DB getötet (0x40ee00) [H].
  - **0x1000 = XL** (38 Autocannon, 39 Missile Crab, 40/41 Mobile Base, 74, 76): prüft **2×2 Kacheln (x..x+1, y..y+1)** [H].
  - Wasp/Bomber/Mauern haben andere Klassen bzw. 0 → für Flieger irrelevant (s. 4.).
- **Gebäude**: Grundflächen-Tabelle **0x46e5a0**, Einträge 24 Byte `{unit_id, breite, höhe, ?, ?, maske}`, Ende bei id −1 [H].
  Maske: Bit31 abwärts, zeilenweise; Bit gesetzt = fest. Beispiele: Outpost(58) 4×3 0x6E000000 (`.XX. / XXX. / ....`), Clanhall(59)
  5×4 0x33B80000, Machine Shop(60) 4×4 voll, Türme 2×2 0xC0000000 (nur obere Reihe fest), Mauern 69–72 1×1 voll [H].
  - Platzieren: **0x40dc50** (orig entity_40DD00) ruft je Kachel 0x40ee00 mit a4=0 (fest) bzw. a4=0x40 (frei) [H]. Ergebnis:
    feste Kachel **flags = 0xDF** (0x40 weil speed==0, |0x9F), `[+4] = Gebäude`; freie Kachel flags = 0, flags2 |= 0x40 [H].
    Anker = Kachel von `sprite.x/y + (entity+0x6C)->+4/+8` [M].
  - Entfernen (Zerstörung/Verkauf/Abbau): **0x40dd20** (orig 40DDD0) → 0x40f0b0 je Kachel: flags &= 0x20, flags2 &= 0xE0 (und
    0x40 weg), Zeiger = 0 [H].
  - Aufrufer 0x40dc50: Gebäude-Handler 0x402bc0, 0x4034c0, 0x4035d0, 0x407240…, Mobile Outpost 0x427900 u.a. [H xrefs].
- **Praktische Regel für die DLL (A*)** [M, aus obiger Logik abgeleitet]:
  `statisch blockiert = (flags & 0x60) != 0` – deckt Gelände (0x5F/0x3F) UND feste Gebäudekacheln (0xDF) ab; Fahrzeugkacheln
  (0x9F) haben kein 0x60. Für XL alle 4 Kacheln prüfen. Einheiten (`flags & 0x1F` ohne 0x60) als dynamische Kosten behandeln, nicht als Wand.
  Lesen ohne Schreiben ist unkritisch; **nie** selbst in das Array schreiben.

### 2. Belegung durch Einheiten
- Reservieren: **0x40ee00** (orig boxd_40EEB0) `int __fastcall(Entity*, map_x, map_y /*stack*/, int moving /*stack*/)`, ret 8 [H].
  - Infanterie (UnitStat+0x30): nimmt Wunschplatz `entity+0xA4`, sonst Ersatz aus Tabelle **0x465640** `int[32]` (Belegungsmaske →
    höchster freier Platz; 31 → 5 = voll) [H]. Setzt `flags |= 1<<slot`, `flags2 |= moving<<slot`, `[+4+slot*4] = e`; gibt slot zurück, 5 = Fehlschlag.
  - Fahrzeug: nur wenn `flags & 0x1F == 0` (oder schon eigene Kachel, oder Walz-Fall); setzt `flags |= 0x9F`, `flags2` Bits0..4 =
    moving ? 0x1F : 0, `[+4] = e`; ret 0, sonst 5 [H].
- Freigeben: **0x40f0b0** (orig 40F160) `(Entity*, map_x, map_y, slot)` [H]. Bewegt-Flag setzen/löschen: **0x40f180** (orig 40F230),
  Wrapper **0x40dea0** `__fastcall(Entity*, int moving)` (XL: 2×2 um Sprite) [H].
- Die Einheit reserviert **beim Überschreiten einer Kachelgrenze**: **0x40d9e0** (orig entity_40DA90) prüft `sprite.x+x_speed`,
  reserviert neue Kachel (0x40ee00, moving=1), gibt alte frei und schreibt `entity+0xA4` (Platz), **+0xA8/+0xAC = aktuelle Kachel x/y** [H].
  Klappt das nicht, liefert sie den 0x40e9a0-Code zurück und die Bewegung hält an/plant neu [M].
- Platz-Versatz in der Kachel (0x40eff0 dx / 0x40f050 dy) [H]: Infanterie Platz 0 = Mitte (0x1000,0x1000), 1 = (0x800,0x800),
  2 = (0x1800,0x1800), 3 = (0x800,0x1800), 4 = (0x1800,0x800); Fahrzeug 0x80 = Mitte 0x1000; XL = 0x1D00.
  → **Formation: 1 Fahrzeug je Kachel, bis 5 Infanteristen je Kachel, XL 2×2.** MOVE-Ziele kachelgenau vergeben genügt;
  das Spiel rastet selbst ein (entity_move: `(dst & ~0x1FFF) + dx(slot)`) [H].
- **Gleicher Spieler blockiert sich gegenseitig: ja.** Nur Feind-Infanterie gegen „Walz“-Fahrzeuge ist frei; verbündete/eigene Einheiten
  blockieren immer (Code 1 oder 3) [H].

### 3. Bewegung: entity_move und „Wegfindung“ des Spiels
- **entity_move 0x41a1b0** [H]: ignoriert, wenn side ≠ oder (order==MOVE und gleiche Zielkachel und `entity+0x8`==0); prüft
  Kartengrenzen; `+0x274/+0x278 = 0`; Yield 0x445390; order=1; Ziel `+0xFC/+0x100` = eingerastet; **0x414380** verschiebt nur bei XL
  ein blockiertes Ziel um 1 Kachel nach links/oben; 0x40dea0(e,1) = „bin in Bewegung“; mode = 0x4159f0.
  → **Keine Suche nach freier Ersatzkachel** für normale Einheiten/Infanterie [H].
- **move/attack-Modus 0x4159f0** ruft jedes Mal (Start und nach jedem Warten/Neuplanen) **0x41b8b0** (orig entity_41B970)
  `int __fastcall(Entity*, x, y /*stack*/)` ret 4 mit dem aktuellen Ziel `+0xB0/+0xB4` (wird in 0x413c50 aus +0xFC/+0x100 kopiert) [H].
  Das ist **keine echte Wegsuche**: Bresenham-Linie Kachel für Kachel (0x41b970 flach / 0x41bba0 steil), jede Kachel mit 0x40e9a0
  geprüft, Hindernis-Ein-/Austritte als Wegpunkte gemerkt (0x41bdd0), Auswertung 0x41bfa0 [H Ablauf / M Deutung der Codes].
  Ergebnis in `+0x270`, Sprungtabelle 0x415c50 [H]:
  - 0 = Linie frei → direkt fahren; 1 = Hindernisse → Wegpunkt-Liste abarbeiten + **Hindernis entlang tasten** (Mode 0x415fa0,
    links/rechts-Richtung in +0x260/+0x264); 2 = Ziel durch Einheiten zu → bis **letzte freie Kachel vor der Blockade** (`+0x268/+0x26C`);
    3 = nur bewegte Einheiten im Weg → Ausweichpunkt; 4 = Bug-artiges Umrunden (0x417490, Abbruch nach 2×Manhattan-Distanz);
    5 = wie 2, sonst warten. Warten = 0x417da0: zufällige Pause bis ~250 Ticks, dann neu planen [M].
  - Zähler `+0x274`/`+0x278` (stru224 field_50/54) steuern, ob bewegte bzw. stehende Einheiten beim nächsten Plan ignoriert werden [M].
- **Wegpunkt-Arrays je Entity** (Kachelkoordinaten, je 10 int) [H Offsets]: `+0x15C` x / `+0x184` y = Wegpunkte (−1 = leer),
  `+0x1AC`/`+0x1D4` = Eintritt ins Hindernis, `+0x1FC`/`+0x224` = Geländetreffer, **`+0x24C` = Anzahl (_28_indexer)**,
  `+0x250/+0x254` aktueller Wegpunkt (Kachel), `+0x268/+0x26C` letzte freie Kachel. Abgearbeitet wird **rückwärts** (0x415c70 dekrementiert +0x24C).
  **Eigene Wegpunkte direkt hineinschreiben lohnt nicht**: 0x41b8b0 setzt +0x24C=0 und die Arrays auf −1 bei JEDEM Neuplanen
  (jede Blockade/Warten/neuer Befehl) [H]. Außerdem nur 10 Plätze und an das Tast-Verhalten gekoppelt.
- **Empfehlung für die DLL** [M, ungetestet]: eigener A* auf Kacheln (statisch: `flags & 0x60`; XL 2×2), Pfad zu **geraden Teilstücken**
  glätten, deren Bresenham-Linie frei ist (dann liefert 0x41b8b0 Code 0 und das Spiel fährt einfach geradeaus), und **je Teilstück ein
  MOVE (0x5F4)** schicken. Nächsten Wegpunkt schicken, wenn `+0xA8/+0xAC` (aktuelle Kachel) die Zielkachel erreicht hat oder ≤1 Kachel davor
  ist (bei Ankunft in der Zielkachel wechselt die Einheit sonst in den Arrive-Modus und bleibt kurz stehen). Bei Steckenbleiben
  (`+0x40` ≠ 0x4159f0-Familie / Position ändert sich N Ticks nicht) neu planen. Formation: Zielkacheln vorab mit `flags & 0x60 == 0`
  und `flags & 0x1F == 0` (Fahrzeuge) bzw. freien Plätzen (Infanterie) wählen; Belegung ändert sich laufend, nur als Hinweis nehmen.

### 4. Flieger
- Wasp (43) / Bomber (44): Größenklasse 0x80, aber eigener Handler (OpenKKND `Scripts/Aircraft.cpp`, stru31-Liste) **ohne jeden
  boxd-Zugriff** [M: keine Referenz im OpenKKND-Aircraft-Code; Steam nicht einzeln geprüft]. Sie belegen keine Kacheln und werden vom
  Kachel-Array nicht blockiert → für die DLL aus Wegfindung und Formation ausnehmen (unit_id 43/44, auch 42/45 Ultralight/Kamikaze mit Klasse 0).
