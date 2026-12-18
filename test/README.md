# Test Directory

This directory is intended for PlatformIO Unit Testing.

## Web layout host test

Run from the project root (requires a C++11 compiler, no hardware):

```sh
sh test/host/test_web_layout.sh
```

The test compiles the actual layout helpers and Home handler with minimal host
stubs. It checks all existing navigation targets and active tabs with MQTT enabled
and disabled, plus the eight EG relay controls and AC dimmer. It does not test
hardware or replace the firmware builds.

The test also verifies that Home uses the chunked streaming path:
`CONTENT_LENGTH_UNKNOWN`, PROGMEM header/footer output, multiple dynamic
blocks, and eight relay blocks followed by a single finalization block.

The same test supplies names containing `&`, `<`, `>`, `"`, and `'`. It verifies
HTML text/attribute escaping and JSON escaping of quotes, backslashes and control
characters without changing the NVS values.

The live-state portion verifies `/home_state` JSON with exactly eight relay
values, a 0-100% AC-dimmer brightness and its boolean on/off state.

The layout test also verifies the visible-home polling contract: cache-free
`/home_state` fetch, 5-second abort timeout, 2/4/8-second error backoff,
1-second success reschedule, eight-relay validation and a visible status error.

The relay portion verifies the JSON AJAX response, rejection of non-numeric
relay indices, legacy-compatible status text and absence of optimistic JavaScript
state switching.

The P1.7-P1.9 host checks verify:
- AC dimmer `oninput`/`onchange`, 250-ms debounce, 5-second timeout and one retry.
- `/edit` navigation and R16-R23/AC-dimmer edit fields.
- MQTT and Ethernet status fields in the actual source/HTML contract.

P2 adds host coverage for strict integer/range parsing, including 0-7 relays,
0-100 dimmer values and MQTT ports 1-65535. It does not replace broker/retained
Home Assistant or hardware acceptance tests.

P3 source checks verify the 10-second Ethernet startup wait, `ETH.begin()` without
manual GPIO overrides, static IP configuration, regular WebServer/OTA handling,
EG timer/automation integration and reset/heap diagnostics. Offline cable insertion
and real-device heap measurements remain hardware acceptance tasks.

An optional output path writes the rendered Home HTML with MQTT enabled for
desktop/mobile browser checks:

```sh
sh test/host/test_web_layout.sh /tmp/wt32-eg-layout.html
```
