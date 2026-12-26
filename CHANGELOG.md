# Changelog

## Unreleased · Ask before sending speech online

- **Nothing you say leaves the box until you agree.** The first time you switch on *Answer any question* or pick a mode that would use the internet (*Only when stuck*, *Always*, *Home AI*), a screen says what is sent (the recording after the wake word, and the reply to be spoken), where (OpenAI, or the home computer you typed in), that nothing is sent before the wake word or while muted, and that recordings stay in memory only. *Not now* leaves everything on the box; *I agree* allows it.
- **Settings → Online brain → Send speech online** shows whether you agreed. Switch it off to take it back at once; switch it on to read the screen again. Factory reset forgets it.
- Enforced in three places so one bug cannot leak audio: the router never picks an online route without consent (Always ask says why instead), the online brain reports itself unavailable, and the upload functions refuse with `ESP_ERR_NOT_ALLOWED`.
- **Upgrading:** a box that already used the online brain will answer offline until you agree once. That is on purpose.
- Saved as the one-byte NVS pref `consent`, holding the version of the wording agreed to; changing what is sent bumps `BUDDY_UPLOAD_CONSENT_VERSION` and asks again.
- Host tests: no mode routes online without consent; Always ask explains the decline.
- **Untested on device.**

## Unreleased · Alarm clock

- **Settings → Sound → Alarm**: set a time on two thumb-sized rollers (24-hour), pick *Weekdays*, *Every day*, *Weekends* or *Once*, and switch it on. The page says when it will ring next ("Rings in 7 h 05 min"), or that it is waiting for the clock. *Test the sound* rings it straight away.
- **When it rings**: a chime, then the buddy says the time with the same offline clips as "what time is it", so the alarm needs no new recordings in the nearly full storage partition. It rings every 30 s, up to 6 times (about three minutes), then gives up quietly.
- **To stop it**: tap the screen anywhere, or say the wake word.
- **It only rings with a clock set over Wi-Fi.** A box that started offline does not know the time, and an alarm guessed from that would be confidently wrong.
- *Once* switches itself off after ringing. The alarm is saved in NVS (`alarm_on`, `alarm_h`, `alarm_m`, `alarm_d`) and survives a restart.
- Serial console: `alarm`, `alarm 7:30 weekdays`, `alarm off`, `alarm ring`, `alarm stop`.
- The schedule, the words and the console parser are in `core/buddy_alarm_logic.c` with host tests (a simulated week checked twice a minute rings exactly five times for a weekday alarm).
- **Untested on device.**

## Unreleased · Live readings page

- **Settings → Live readings**: one page, refreshed every second, of what the box can measure right now: uptime, last reset reason, internal RAM (free and lowest since boot), PSRAM, Wi-Fi and address, wake words / commands / misses heard since boot, audio faults (front-end frames missing, speech events lost), live mic level or "muted (switch)", motion chip, accelerometer and gyro axes, battery (smoothed voltage, estimated %, LOW flag, or "no cell"), and the backlight (shows when auto-dim has lowered it).
- Anything the box cannot measure says **UNKNOWN** and why (no dock, no chip, speech not running), never a zero. Unknown rows are greyed.
- New counters in `voice_wakeword_get_stats()` feed the voice and audio rows. Read-only: the page starts no tests and writes nothing.
- Wording is in `ui/ui_readings_logic.c` with host tests.
- **Untested on device.**

## Unreleased · Auto-dim

- **The screen dims when nobody is using the box.** Settings → Face → *Auto-dim*: *After 2 min* (default) drops to a third of your brightness after 2 minutes and to 10 % after 10; *Saver* does the same after 30 s and 3 min; *Never* turns it off. It never goes fully dark, and the wake word keeps working on a dim screen.
- A touch, the wake word, a shake or pick-up, somebody walking up (radar), or the buddy talking or listening brings full brightness back at once. Dimming fades down over a few seconds.
- A latched low battery switches *After 2 min* to *Saver* until the cell recovers.
- Each change is logged (`power: Backlight -> 30% (idle 120 s, profile 1)`), so a battery-life run can show what the screen was doing.
- The decisions are in `core/buddy_power_logic.c` with host tests. Saved as the one-byte NVS key `dim`.
- **Untested on device.**

## Unreleased · Pick the theme on the box

- **Settings → Face → Theme**: choose Paper (day) or Ember (night) on the touchscreen. The choice is saved and used from the next start; picking a different theme offers "Later" or "Restart". The menuconfig theme is still the default until something is picked.
- **"Eyes follow tilt" is remembered** across restarts (it used to switch itself back on).
- Both live in their own one-byte NVS keys (`theme`, `gaze`) next to the settings blob, so the saved settings layout did not change and nothing had to be migrated. A factory reset clears them.
- **Untested on device.** Host tests pass; the firmware build is checked by CI.

## Unreleased · Steadier battery, tested gestures

- **Battery reading rides over speaker dips.** The voltage is now a ~30 s moving average (weighted by elapsed time, so a screen that polls often gets the same answer as one that polls rarely). A dip while the buddy talks barely moves the "~%"; a real discharge is followed within a couple of minutes. A cell put in, taken out or swapped for a charged one is believed at once.
- **The low-battery warning latches.** It sets when the average falls under 3.45 V and clears only once it is back above 3.60 V, so a reading hovering on the line no longer flickers between "low" and "fine" or re-arms the spoken warning.
- The shown percentage moves in steps of 2 or more, so ADC noise on a boundary does not flicker 41-42-41.
- `battery` in the serial console now reports `raw_mv` (this measurement) beside `battery_mv` (the average). The `BATT,...` log line gains a sixth column, `smoothed_mv`; column 4 is still the raw measurement, so battery-life logs stay comparable.
- **Shake and pick-up detection moved to `core/buddy_gestures.c`** with host tests: a box at rest for ten simulated minutes makes no gestures; three quick jolts are one shake, with a 2 s quiet time; slow desk bumps, one long push and a reading chattering on the threshold are not shakes; pick-up and set-down need a held lean. A test also reproduces the old false shakes from the doubled accelerometer scale, which is why the at-rest check stays. A shake and a lean change in the same sample now both fire (before, one could be lost).
- Re-zeroing the motion sensor (`motion zero`) clears the gesture history.
- Settings page headers use the theme's on-accent colour instead of hard-coded white: 5.7:1 on Ember (was 3.3:1), unchanged on Paper.
- **Untested on device.** Host tests pass (34,030 checks); the new and changed C files compile with -Wall -Werror (the new logic also with the ESP32-S3 compiler). A full `idf.py build` was not run for this change.

## Unreleased · More faces and a live status chip

- **Six new expressions**: angry, laughing, crying, worried, grateful and embarrassed (55 in total). Jokes now get a laugh, "thank you" gets grateful, compliments get embarrassed. The online brain may use `[laughing]`, `[worried]` and `[grateful]` too.
- **Three new face marks**: a music note while singing, a twinkle for starry and amazed, and a "popping vein" for angry. Same two-strokes-and-a-dot budget as the others.
- **Three new antics**: big laugh, grumble, caught staring.
- **Status chip** in the free top-left corner (it docks beside the timer pill when a timer runs). It shows only real state: *Mic off* while the mute switch is on (always wins), a live five-bar microphone meter while listening, *Online* while a home or cloud request is out, and the time once the clock has synced over Wi-Fi. Nothing shows when there is nothing true to say. Switch it (or just the clock) off in `idf.py menuconfig` → Desk Buddy appearance.
- **Glance page**: swipe the face left or right (or type `glance` in the serial monitor) for a full-screen desk clock: the date, the time in 60 px digits, and tiles for room temperature, humidity and battery (marked as an estimate). Missing readings show "--" with the reason (no dock, no cell, clock not set). A tap, a swipe, the wake word or 20 s alone brings the face back. Its digits are a small Montserrat subset (OFL) generated with lv_font_conv.
- Taps on the face now react on release (short click) rather than on press, so a swipe no longer also sets off an antic.
- The glance page shows a running timer under the clock ("Timer 4:32", same digits as the pill), and goes back to the face whenever the buddy says something (a timer ending, low battery), so a reaction is never hidden behind the clock.
- The timer pill no longer raises itself over the settings, calculator and glance pages every second.
- The status chip no longer raises itself to the front on every refresh, which would have drawn it over the settings, calculator and glance pages.
- **Simulator**: the status chip and glance page work in the browser too (swipe the screen sideways, press G, or use the Glance page button). The simulator never opens your microphone, so its meter follows a made-up voice while a phrase is said, and its clock is the browser's.
- The recorder exposes the live microphone peak for the meter (`voice_recorder_get_live_peak()`); the chip's decisions are host-tested.
- **Untested on device.**

## Unreleased · More expressive face

- **Face marks**: a floating "Z z" when asleep, a bead of sweat (nervous, exhausted on low battery), a tear (sad), "?" (confused), "!" (shocked when the timer ends, surprised when picked up), a heart (love). Built from two strokes and a dot each; no images, no fonts, no layer buffers.
- **Muted face**: the mute switch now shows on the screen. Soft eyes and stitched lips while muted, with a caption, and the face holds still until the switch goes back. `muted` cannot be set by a cloud reply.
- **Moods fade**: a reply's expression relaxes to neutral after 90 s alone, then sleepy at 5 min, then asleep at 15 min. Device-state faces (listening, thinking, speaking, muted) never drift.
- **Tickles**: three quick taps start a giggle fit; seven make the buddy scrunch up and give in.
- Three new antics: daydream, aha, giggle fit.
- Simulator mirrors all of it (marks, mute face, drift, tickles), generated from the firmware tables.
- New host tests for marks, mood drift and tickle detection.
- **Untested on device.**

## Unreleased · Beginner guide and secure development

- New [docs/GETTING_STARTED.md](docs/GETTING_STARTED.md): install, build, find the port, flash, recover and change the code on Windows, macOS and Linux, with official download links, a troubleshooting section and accessibility notes. macOS and non-Ubuntu Linux steps follow Espressif's v5.5.5 instructions and are **not yet walked through** for this project.
- New [docs/GITHUB_SECURITY.md](docs/GITHUB_SECURITY.md): account and repository settings checklist (2FA, secret scanning, push protection, Dependabot, rulesets, Actions permissions).
- `scripts/check_secrets.py` (standard library only) replaces the inline `git grep` secret checks in CI and the release workflow. It no longer mistakes words like `desk-buddy` for `sk-` keys, also catches GitHub/AWS/Google/Slack tokens, private keys and Wi-Fi passwords, and refuses files such as `sdkconfig` and `.env`. Tests in `tests/test_check_secrets.py`.
- `.githooks/pre-commit` runs the same check before every commit (`git config core.hooksPath .githooks`); `.pre-commit-config.yaml` for pre-commit.com users.
- `.gitignore` covers `sdkconfig.*` variants, loose firmware images, ELF/map files, more key formats, flash-encryption and signing keys, and virtualenvs.
- `.github/dependabot.yml` for GitHub Actions and the desktop app's npm packages.

## Unreleased · More offline phrases

- 20 new offline phrases (127 to 147 English), kept under the ~150 internal-RAM ceiling agreed with the boot-memory work: new wordings for time, date, jokes, volume, goodbyes, thanks, compliments and cheering up, plus timers for three and fifteen minutes.
- New offline answers: riddles, "say that again" (repeats the last reply word for word, kept in PSRAM), "never mind", an honest "what is the weather like" (no forecast, points at the room sensor), favourite colour, "i am so bored", and screen brightness up/down by voice.
- More variety in existing replies; the "there is no battery in me" fact now allows for the dock battery.
- 37 new voice clips (about 290 KB); the storage image was checked with spiffsgen and still fits with about 95 KB spare.
- **Untested on device.**

## Unreleased · Home AI brain mode

- New **Home AI** brain mode: unmatched questions go to `tools/home_brain/home_brain.py` on a computer on the LAN (Whisper + llama3.2 via Ollama + local TTS), with no OpenAI key, account or bill. Falls back to offline answers when it is not set up; a 1.5 s health probe catches a switched-off PC. **Untested on device.**
- Settings layout v8 (`home_brain_url`), migrated from v7 with every field kept.
- Router tests for the new mode; wire-format tests for the home brain server.

## 2026-10-21 · repository created

- Imported Desk Buddy firmware v3.7.1 (Unlicense / CC0) with the BOX-3 board support component (Apache-2.0) and the pinned `dependencies.lock`.
- Verified `idf.py build` on ESP-IDF v5.5.5 (see `docs/BUILD_RESULTS.md`).
- Added the web simulator (`web/`), generated from the firmware tables by `tools/extract_firmware_data.py`.
- Added README art rendered from the same tables by `tools/render_readme_art.py`.
- Added CI: firmware build in the official ESP-IDF v5.5.5 container, host tests, data freshness, GitHub Pages deploy.
- `spiffs/openai_key.txt` is no longer shipped; use `spiffs/openai_key.example.txt`.
