# Design

One visual world for the box, the simulator site and the browser installer.

## The idea

The buddy lives on a desk. So the screen, the site and the installer are drawn as **ink on warm paper**, with **one vermilion** spent only on the face, on primary actions and on state. At night the same desk gets **Ember**: warm near-black with a brighter face, so the box does not light up the room.

What this replaced, and why: the previous look was pure white with Espressif red everywhere, plus web-template habits (labels above every heading, gradient text, frosted-glass nav, blurred colour blobs, the same fade-in on every section). Two of its colour pairs also failed WCAG contrast on the device (see below).

Guided by the design skills in the project uploads: *impeccable* (craft floor, Operate vs Persuade modes, the list of template habits to refuse), *taste*, the Apple HIG skills (touch targets, legibility at arm's length), and the animation skills (motion conveys state, exits faster than entrances, ease-out).

## Palette

Source of truth: `main/face/face_theme.h`. The site's CSS variables copy the PAPER values and say which define each one mirrors.

| Token | Paper (day) | Ember (night) | Used for |
|---|---|---|---|
| FACE | `#E8362D` | `#FF5B4A` | Eyes, brows, mouth. Never for text. |
| ACCENT | `#C42A20` | `#F25A4C` | Accent text, primary buttons, toggles, urgent states |
| ACCENT_PRESSED | `#9E1F17` | `#B9372B` | Pressed accent |
| BLUSH | `#F3B4AB` | `#6A2A24` | Blush circles; text selection on the site |
| BACKGROUND | `#F6F3EE` | `#13110F` | Screen and page |
| SURFACE | `#EBE6DF` | `#25211D` | Chips, caption sheet, settings rows |
| SURFACE_BORDER | `#D9D2C8` | `#3A342E` | Hairlines, pressed chips |
| TEXT | `#1E1B18` | `#F1ECE5` | Body text |
| TEXT_MUTED | `#5F5952` | `#A39A90` | Secondary text |
| ON_ACCENT | `#FFFFFF` | `#13110F` | Text sitting on ACCENT |

### Contrast (WCAG 2, computed)

| Pair | Paper | Ember | Old palette |
|---|---|---|---|
| Text on background | 15.5 | 16.0 | |
| Muted text on chip surface | 5.6 | 5.8 | **2.9 (fail)** |
| Accent text on caption surface | 4.6 | 4.8 | **3.8 (fail)** |
| Accent text on background | 5.1 | 5.7 | |
| ON_ACCENT on accent | 5.7 | 5.7 | 4.2 (white on old red) |
| Face shapes on background (graphics, 3:1 needed) | 3.8 | 6.1 | |

The settings header draws its title in `FACE_COLOR_ON_ACCENT`: 5.7:1 on Ember (it was hard-coded white, 3.3:1).

## Type

- **Device:** Montserrat 12/14/16 (already compiled in). No new fonts in flash.
- **Site:** Bricolage Grotesque for headings, Instrument Sans for text and UI, JetBrains Mono only for code and measured data, Montserrat inside the simulated screen because that is the firmware's font.
- Numbers use tabular figures on the site. On the device the timer pill reserves the width of `00:00`, because Montserrat's digits are proportional and the pill used to twitch every second.

## Shape

Radius steps: 8 (small controls), 12 (chips), 14 (caption sheet, cards), 22 (large panels). Hairline borders instead of glows. Shadows, where they exist on the site, have an offset and a soft blur. The device uses no shadows at all: LVGL shadows cost draw time and RAM.

## Motion

- Motion only ever reports a state change. Nothing animates for decoration.
- Device caption: rises 8 px and fades in over 180 ms (ease-out), leaves in 120 ms. It animates colour alpha and translation only, never LVGL's object-wide `opa`, which would render through an off-screen layer buffer in internal RAM. `CONFIG_BUDDY_UI_REDUCED_MOTION` turns it off.
- Site: one authored moment (the hero title settles, then the 3D device). Sections no longer fade in one by one. `prefers-reduced-motion` turns animations off.

## Expression: marks, fading moods and tickles

The face says more with three small additions, each one driven by something that really happened. Nothing here invents an event.

**Marks.** A small symbol beside the face, in the face colour, made from at most two strokes and one rounded dot (`face_view.c`, `s_mark_specs`). An emotion owns at most one mark (`face_emotions.c`, `s_emotion_marks`), so a mark appears only when some event asked for that emotion:

| Mark | Worn by | Typical real trigger |
|---|---|---|
| Z z, drifting up | asleep | 15 minutes with no touch, wake word or arrival |
| bead of sweat | nervous, panic, sheepish, exhausted | battery reading below the low threshold; "how much memory is free" when RAM is tight |
| tear | sad, pleading | offline replies that call for it |
| ? | confused, sceptical | "I did not hear anything", an unmatched phrase |
| ! | surprised, shocked, alarmed | timer finished, box picked up |
| heart | love, starry | "I love you" and similar replies |
| stitches over the mouth | muted (status only) | the physical mute switch is on |

Marks sit beside the right eye (clear of the sensor chip and the timer pill), under the left eye (tear) or on the mouth (stitches). They bob a few pixels unless *Reduced motion* is on. Only the mark's own widgets move; object-wide opacity is never animated.

**The muted face.** `hw_buttons_is_muted()` is polled on the LVGL task every 150 ms. While the switch is on, the face rests in *muted* whatever mood a reply last set, idle and tap antics are held off, and the caption says "Microphone off. I can't hear you." The name `muted` is status-only: `face_emotion_from_name()` refuses it, so a cloud reply tagged `[muted]` cannot make the buddy look muted while the microphone is live.

**Moods fade.** `face_mood.c` relaxes the last reply's expression to neutral after 90 s with nobody interacting, then sleepy at 5 minutes, then asleep at 15. Listening, thinking, speaking and muted never drift: they report what the device is doing. A sleepy buddy only yawns now and then; an asleep one keeps still.

**Tickles.** One tap is one random antic, as before. Three quick taps (under 900 ms apart) set off a giggle fit; seven make it scrunch up and say "Okay, okay! I give up!".

Every number above is a `#define` in `main/buddy_config.h` or `face_view.c`, and the web simulator reads the same values through `tools/extract_firmware_data.py`.

## Choosing the theme on the device

`idf.py menuconfig` → *Desk Buddy appearance* → *Screen theme* sets the default: Paper or Ember. On the box, Settings → Face → *Theme* overrides it; the choice is saved in NVS (key `theme`) and applied at the next start, because colours are read when a widget is created. `face_theme_set()` is called once in `app_main()`, before the first screen is built.

## Memory

Both palettes are `const` (flash). The theme selector is one byte of RAM. Applying the theme re-initialises LVGL's existing default-theme styles in place, with no new allocation. The caption animation allocates one transient `lv_anim_t` from the LVGL heap while it runs.

## Status

| Change | State |
|---|---|
| Palettes, theme selection, caption fade, timer pill | **UNTESTED** on device. Compiles against the project's LVGL 8.4 headers (gcc `-fsyntax-only`, both themes, motion on and off); host tests pass. No `idf.py build` yet. |
| Face marks, muted face, mood fading, sleep stage, tickles, three new antics | **UNTESTED** on device. Compiles against LVGL 8.4 headers (gcc `-fsyntax-only`, motion on and off); host tests cover the mark table, mood drift and tickle detection; the simulator draws the same marks. No `idf.py build` run locally (CI builds it). |
| Site and installer restyle | **VERIFIED IN TEST**: rendered in headless Chromium at 1440 px and 390 px, no console errors, no horizontal scroll. |
