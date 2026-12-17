# studna2 — Řídicí jednotka studny

Firmware pro STM32L051C8Tx. Měří výšku hladiny vody ve studni (4–20 mA senzor, 0–300 cm), posílá data bezdrátově (RFM12B, formát IT+) a při přítomnosti napájení čerpadlové rozvodnice (VIN=1) řídí motorický ventil pro pravidelný odběr vody.

---

## Hardwarové rozhraní

| Signál | Pin | Popis |
|---|---|---|
| ADC senzor | — | 4–20 mA, 0–300 cm (kanály 3, 5, 7 s oversampling ×16) |
| VIN\_DET | PB7 | Detekce napájení rozvodnice (vstup, bez pull) |
| RE\_OUT1 | — | Relé — otevřít ventil (pulz tPu s) |
| RE\_OUT2 | — | Relé — zavřít ventil (pulz tPu s) |
| REF\_EN | — | Napájení referenčního zdroje senzoru |
| DCDC\_EN | — | Napájení DC/DC pro smyčku 4–20 mA |
| TM1637 | — | 4místný 7-segmentový displej (bez des. teček, s dvojtečkou) |
| LED\_TX | — | Indikace RF přenosu |
| LED\_OPEN | — | Indikace stavu ventilu |
| MEAS | — | HW indikace aktivního měření (zapojeno na REF\_EN/DCDC\_EN) |
| BTN\_SET | — | Tlačítko SET |
| BTN\_OPEN | — | Tlačítko OPEN (enter/potvrdit) |
| BTN\_PLUS | — | Tlačítko PLUS |
| BTN\_MINUS | — | Tlačítko MINUS |
| RFM12B | SPI | Bezdrátový přenos, IT+ formát, CRC-16 (0xA001) |
| LPTIM1 | LSE | Časovač pro STOP mód (32 768 Hz / 32 = 1024 Hz) |
| IWDG | — | Watchdog, timeout ~14 s |

**Ventil** je motorický — drží polohu bez napájení. RE\_OUT1 i RE\_OUT2 se aktivují vždy na dobu **tPu s** (konfigurovatelné), pak se vypnou. Napájení ventilu je odvozeno z VIN; při výpadku VIN nelze ventil ovládat ani čerpadlo není napájeno → systém je bezpečný.

---

## Konfigurační parametry

| Parametr | Rozsah | Default | Uložení |
|---|---|---|---|
| Interval spouštění | 0–168 h | 24 h | EEPROM |
| Min. doba otevření | 0–300 s | 60 s | EEPROM |
| Max. doba otevření | 1–120 min | 30 min | EEPROM |
| Doba pulzu ventilu | 10–30 s | 15 s | EEPROM |
| Min. hladina | 50–300 cm | 150 cm | EEPROM |
| Nouzová hladina | 10–200 cm | 50 cm | EEPROM |

Hardcoded konstanty (nelze měnit z menu):

| Konstanta | Hodnota |
|---|---|
| Interval měření / obnovy displeje (VIN=1) | 60 s |

**EEPROM:** datová EEPROM STM32L051 (`0x08080000`, 2 KB). Magic byte ověřuje platnost; při neshodě se načtou defaulty a uloží.

### Krokování intervalu spouštění

Hodnoty parametru `Int` v hodinách:

```
0, 1, 2, ..., 24, 30, 36, 42, 48, 72, 96, 120, 144, 168
```

- `0` = automatický cyklus vypnut (manuální spouštění přes menu zůstává)
- 1–24: krok **1 h**
- 24–48: krok **6 h**
- 48–168: krok **24 h**

---

## Režim VIN=0 — monitoring

Ventil není dostupný. Zařízení funguje jako bateriový monitor hladiny v STOP módu.

**Hlavní smyčka:**

```
Pokud eta > 3600 s  nebo  stisk BTN_SET:
    Změřit hladinu
    Zobrazit na displeji po dobu 3 s
    Vypnout displej
    eta = 0

Odeslat RF rámec
Čekat pseudonáhodně 4–7 s (LPTIM1, STOP mód)
eta += delay
```

RF parametr `last_cycle_min` = délka posledního čerpacího cyklu v minutách (sdílená proměnná, přežívá přechody VIN). Při prvním spuštění = 0.

---

## Režim VIN=1 — řízení ventilu

### Boot sekvence

```
1. MCU boot
2. Načíst konfiguraci z EEPROM (nebo defaulty)
3. Aktivovat RE_OUT2 na tPu s  →  garantovat stav ZAVŘENO
4. Změřit hladinu, zobrazit na displeji
5. Zahájit normální provoz
```

### Algoritmus čerpacího cyklu

```
TRIGGER: elapsed >= interval  (nebo manuální Out v menu)

── Předběžná kontrola  [pouze naplánovaný cyklus, ne manuální] ──
   Pokud h < h_Em (nouzová hladina):
       → Cyklus se nespustí. last_cycle_min = 0. Reset časovače intervalu. Čekat na příští cyklus.

── Fáze 0: Otevření ventilu (tPu s) ──
   Aktivovat RE_OUT1 → odpočet "OP xx" na displeji → deaktivovat
   LED OPEN: off → on (nastaví se po pulzu)

── Fáze 1: Proplach potrubí (0–300 s) ──
   Spouští se, pokud h >= h_Em, nezávisle na h_Lo.
   Trvá min_time sekund, nezávisle na h_Lo.
   Každé 4–7 s: odeslat RF rámec.
   Každých ~60 s: změřit hladinu, aktualizovat displej.
       Ukončit pokud: h < h_Em (nouzová).
   Pokud min_time = 0: tato fáze se přeskočí.

── Fáze 2: Čerpání po hladinu ──
   Každé 4–7 s: odeslat RF rámec.
   Každých ~60 s:
       Změřit hladinu, aktualizovat displej.
       Ukončit pokud: h < h_Lo  NEBO  celkový čas >= max_time.
   BTN_OPEN: okamžité ukončení cyklu.

── Zavření ventilu (tPu s) ──
   Aktivovat RE_OUT2 → odpočet "CL xx" na displeji → deaktivovat
   LED OPEN: on → off (nastaví se po pulzu)

── Po ukončení cyklu ──
   Uložit délku cyklu do last_cycle_min (zaokrouhleno nahoru na minuty).
   Reset časovače intervalu.
   Pokračovat v měření každých ~60 s, RF každé 4–7 s, displej svítí.
```

### Manuální ovládání ventilu (menu — položka Out)

- Přístup přes `SET` → procházení na `Out` → `OPEN`.
- **Toggle stavu**: pokud je ventil zavřen → spustí `OP` pulz (tPu s); pokud je otevřen → spustí `CL` pulz (tPu s).
- Po dokončení pulzu se vrátí do idle a okamžitě změří hladinu.
- Ovládání probíhá bez kontroly hladiny, bez ohledu na interval.

---

## Stavový stroj

```
[BOOT_CLOSE]
      │ po tPu s
      ▼
   [IDLE] ◄──────────────────────────────────────────────────┐
      │                                                       │
      ├─ naplánovaný trigger ──────────────► [OPENING] ───── ┤
      │                                          │ tPu s      │
      ├─ SET ──────────────────► [MENU]          ▼            │
      │                           │  │       [FLUSH]          │
      │                      SET  │  │Out    min_time=0 ───── ┤
      │                   (uložit)│  │+OPEN      │            │
      │                           │  ▼  (pulse)  │ po min_time│
      │                           │ [EDIT]        ▼           │
      │                    OPEN / │  │        [DRAW]          │
      │                    SET    │  │           │            │
      │                           └──┘   OPEN / max_time /   │
      │                                  h < h_Lo             │
      │                                           ▼           │
      │                                      [CLOSING]        │
      │                                          │ tPu s      │
      └──────────────────────────────────────────┘            │
                                                              │
      (VIN výpadek + obnovení → BOOT_CLOSE) ─────────────────┘
```

---

## Zobrazení a indikátory

| Stav | 7-seg displej | LED OPEN | LED TX |
|---|---|---|---|
| Idle (VIN=1) | hladina cm, pr. zarov. | off | bliká při RF |
| Otevírací pulz (tPu s) | `OP xx` odpočet | off → on | — |
| Zavírací pulz (tPu s) | `CL xx` odpočet | on → off | — |
| Proplach (fáze 1) | hladina cm | on | bliká při RF |
| Čerpání (fáze 2) | hladina cm | on | bliká při RF |
| Menu — název parametru | název (1 s), pak hodnota | — | — |
| Menu — položka Out | `Out` (1 s), pak `OP`/`CL` (aktuální stav) | — | — |
| Menu — editace hodnoty | hodnota bliká | — | — |

*LED MEAS: hardware, svítí automaticky po dobu aktivního měření (REF\_EN/DCDC\_EN).*

Příklady zobrazení hladiny (4 znaky, pravé zarovnání):

```
"   5"  →   5 cm
"  50"  →  50 cm
" 125"  → 125 cm
" 300"  → 300 cm
```

---

## Tlačítka (VIN=1)

| Tlačítko | Idle | Cyklus probíhá | Menu | Edit |
|---|---|---|---|---|
| `OPEN` | — | Okamžité ukončení cyklu | Vstup do editace / spustit Out | Potvrdit hodnotu |
| `SET` | Vstup do menu | Zobraz hLo (3 s) | Uložit vše + zpět do idle | Zrušit + zpět do menu |
| `PLUS` | Zobraz čas do příštího cyklu (3 s) | Zbývající čas do tHi (3 s) | Další položka | Zvýšit hodnotu |
| `MINUS` | Zobraz délku posl. cyklu v min (3 s) | Uplynulý čas cyklu (3 s) | Předchozí položka | Snížit hodnotu |

---

## Menu

Vstup: krátký stisk `SET` z idle. Výstup: `SET` (uloží parametry, vrátí se do idle).

Položky se cyklicky procházejí přes `PLUS` / `MINUS`:

```
Int  ←──[PLUS/MINUS]──►  ton  ←──►  tHi  ←──►  tPu  ←──►  hLo  ←──►  hEm  ←──►  Out  (cyklické)
```

| Zobrazení | Parametr | Rozsah | Krok |
|---|---|---|---|
| `Int ` → hodnota | Interval spouštění (h) | 0–168 | 1 (≤24), 6 (24–48), 24 (>48) |
| `ton ` → hodnota | Min. doba otevření (s) | 0–300 | 10 |
| `tHi ` → hodnota | Max. doba otevření (min) | 1–120 | 1 |
| `t Pu` → hodnota | Doba pulzu ventilu (s) | 10–30 | 1 |
| `h Lo` → hodnota | Min. hladina (cm) | 50–300 | 10 |
| `h En` → hodnota | Nouzová hladina (cm) | 10–200 | 10 |
| `Out ` → `OP`/`CL` | Manuální toggle ventilu | — | — |

Sekvence zobrazení při procházení: 1 s název → přepne na hodnotu (pravé zarovnání, mezery vlevo). U položky `Out` se po 1 s zobrazí aktuální stav ventilu (`OP` = otevřen, `CL` = zavřen).

**Editace parametrů** (vstup přes `OPEN` na položkách Int/ton/tHi/tPu/hLo/hEm):
- Hodnota bliká
- `PLUS` / `MINUS`: změna o 1 krok; přidržení > 0,8 s → zrychlení
- `OPEN`: potvrdit a zpět do menu
- `SET`: zrušit změnu a zpět do menu

**Ovládání ventilu** (stisk `OPEN` na položce Out):
- Spustí pulz tPu s (otevřít nebo zavřít dle aktuálního stavu)
- Displej zobrazuje `OP xx` / `CL xx` odpočet
- Po dokončení se vrátí do idle

---

## RF přenos (IT+ formát)

```c
rf12_SendITPlusFrame(
    1,               // SensorId
    !vin,            // low battery flag: 1 = VIN=0 (baterie), 0 = VIN=1 (síť)
    value_cm,        // výška hladiny v cm (0–300)
    last_cycle_min   // délka posledního cyklu v minutách (0 = dosud žádný)
);
```

Přenos probíhá každé **4–7 s** (pseudonáhodně) ve všech režimech. Po každém přenosu MCU spí 4–7 s v STOP módu. Interval měření (~60 s) je nezávislý — mezi měřeními se opakovaně vysílá poslední známá hodnota.

---

## Poznámky k implementaci

- **LPTIM1** (LSE/32 = 1024 Hz): ONESHOT mód, ARR = `tenths × 1024 / 10 − 1` (tenths = počet desetin sekundy). WFE (Wait For Event) bez ISR. Tlačítka a ARRM nakonfigurována jako EXTI eventy (EMR, ne IMR).
- **STOP mód**: `LL_PWR_MODE_STOP` + `LL_LPM_EnableDeepSleep`. Po probuzení HSI16 obnoví `LL_RCC_SetClkAfterWakeFromStop`.
- **ADC**: synchronní hodiny PCLK/2, oversampling ×16 (shift 4), 3 kanály (signál + referenční + záložní), vzorkovací čas 160,5 cyklů. Při každém měření: `MX_ADC_Init()` → kalibrace → měření → `LL_ADC_DeInit()`.
- **Ventilový pulz**: po aktivaci výstupu (RE\_OUT1 / RE\_OUT2) MCU čeká `config.valvePulseS` (10–30 s) v 1s iteracích (`lowpowerWait(10, true)`), displej zobrazuje odpočet, pak výstup deaktivuje. Stav ventilu a LED\_OPEN nastaví na konci pulzu.
- **RF**: `rfSendWait(cm, lowBat, cycleMin)` — odešle IT+ rámec a spí pseudonáhodně 4–7 s. Sdílený seed `rfSeed` zachovává fázi i při přechodech VIN=0↔VIN=1.
- **EEPROM zápis**: pouze při `SET` v menu (uloží všechny parametry najednou). Odemčeno jednou při startu přes PEKEYR.
