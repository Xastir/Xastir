# Known bugs and pinned quirks in interface.c transmit paths

The regression suite for `output_my_aprs_data()` and `output_my_data()`
found two kinds of questionable behavior:

- **Bugs** were clearly wrong: memory errors, or packets that break the
  APRS / AGWPE specs. All of the bugs found so far are fixed.
- **Quirks** ([below](#pinned-quirks)) are inconsistent or surprising
  but not clearly wrong, or their correct form needs a design decision first.
  They are not fixed, because the suite's job is to pin current behavior
  before the refactor described in `src/interface-refactor.md`. Each has a
  `quirk_*` test that pins today's exact behavior, so a refactor can't
  change it by accident. They have no issue text yet.

---

# Pinned quirks

Each `quirk_*` test asserts today's exact output, so it **passes** now and
fails if the behavior changes. A quirk isn't necessarily a bug. Some need
a design decision before anyone can say what "correct" is. The list below
records what each test pins and why it is questionable. It has no issue
text yet.

Run them with:

```sh
cd tests && ./testsuite -k quirk -v
```

If a change alters a quirk **on purpose**, update or delete its test in the
same change and say so in the PR description. If a refactor breaks one
**by accident**, the refactor is wrong, not the test.

Two helpers proposed in `src/interface-refactor.md` change quirks as
designed. Decide which way to go before implementing them:

| Proposed helper | Quirks it changes |
|---|---|
| G2 `add_packet_to_display()`: one clean display format | Q6, Q7, Q8, Q9, Q14 |
| G1 `log_transmitted_packet()`: caller passes the header to log | Q16, depending on which header is passed |

## Position beacons: `output_my_aprs_data()` (`test_output_my_aprs_data`)

### Q1. Timestamped posits always use `@`
**Test:** `quirk_timestamp_ignores_message_type`

Station types 1–3 (and 5) always start with `@`, even when the station is
configured as non-messaging (`!`). APRS101 ch.5 defines `/` for
"timestamp, no messaging" and `@` for "timestamp, with messaging". A
non-messaging station therefore advertises messaging when it sends a
timestamped posit. Fixed posits do honor the setting (`!` vs `=`).

### Q2. Fixed station: course/speed dropped uncompressed, kept compressed
**Test:** `quirk_fixed_compressed_keeps_course`

For a fixed station (type 0), the uncompressed posit has no CSE/SPD. The
compressed posit is built by `compress_posit()`, which always encodes
`my_last_course` / `my_last_speed` into `cs` (`!/6RF_/L&x>7PC…`). The same
station reports motion in one format and not in the other.

### Q3. Compressed posits never carry altitude
**Test:** `quirk_compressed_drops_altitude`

Uncompressed posits add `/A=aaaaaa` when an altitude is known. Compressed
posits drop it entirely. APRS101 allows altitude either in `csT` (T-byte
GGA source) or as `/A=` in the comment (ch.6, ch.9).

### Q4. Type 5 weather posit truncated at 70 characters
**Test:** `quirk_wx_zulu_truncated_at_70`

Type 5 (timestamped position + weather) reuses the 70-character limit of a
timestamped *position* comment, which cuts long weather reports. Type 4
(position + weather, no timestamp) is only limited to 256. APRS101 ch.12
puts no position-comment limit on weather data.

### Q5. Type 5 compressed weather posit truncated at 61 characters
**Test:** `quirk_wx_zulu_compressed_truncated_at_61`

The same as Q4 for the compressed form, with the 61-character limit.

### Q6. Down or transmit-disabled ports still advance the path rotation
**Test:** `quirk_down_port_still_rotates_path` (in both
`test_output_my_aprs_data` and `test_output_my_data`)

`select_unproto_path()` is called for every TNC-type port before the "is
this port up and allowed to transmit" check. A port that is down or has
transmit off still steps through its unproto paths. So when it comes back,
its first beacon doesn't use path 1, and the rotation drifts relative to
the beacons actually sent. Messages (`output_my_data()`) do the same.

AGWPE ports are the exception: they rotate only when they transmit, so a
down AGWPE port keeps its place (`agwpe_down_port_no_rotation`, in both
programs).

### Q7. NET display line has an empty path and a doubled header
**Test:** `quirk_display_net_double_header`

The "TX" line shown in Incoming Data for an APRS-IS port is built as our
TNC header with an empty path, followed by the NET data, which already has
its own header:

```
N7ABC-9>APZTST,:N7ABC-9>APZTST,TCPIP*:!4722.94N/12244.18W>Test
```

### Q8. NET display line reuses the previous TNC port's path
**Tests:** `quirk_display_net_reuses_tnc_path` (posits),
`quirk_display_after_tnc_default_path` (messages)

When a TNC port comes before the NET port, the NET display line shows that
TNC port's path (`…,WIDE1-1,WIDE2-1:N7ABC-9>APZTST,TCPIP*:…`). The path
variable is shared across loop iterations and never cleared.

Messages sent with "DEFAULT PATH" do the same: the NET port's display line
shows the rotation path the TNC port before it chose.

## Messages, objects and igated data: `output_my_data()` (`test_output_my_data`)

### Q9. NET display line has an empty path
**Test:** `quirk_net_display_empty_path`

As Q7, a message sent on an APRS-IS port is displayed as
`N7ABC-9>APZTST,:<message>`, with a trailing comma and no path.

### Q10. Igate path is used on the wire but not shown in the display line
**Tests:** `quirk_tnc_igate_display_empty_path`,
`quirk_agwpe_igate_display_empty_path`

With `use_igate_path`, a command-mode TNC really transmits via the igate
path (`UNPROTO APZTST VIA WIDE2-1`). The display line shows an empty path
(`N7ABC-9>APZTST,:…`), so the operator can't see which path was used.
AGWPE ports behave the same way. If an earlier port in the loop chose a
rotation path, the display line shows that path instead.

### Q11. (retired) TNC and KISS ports: a caller's path beats the igate path

Now the rule for every port type; see Q12. The tests are ordinary tests:
`tnc_custom_overrides_igate`, `tnc_default_overrides_igate`,
`tnc_direct_overrides_igate`.

### Q12. (retired) AGWPE ports: the igate path beat a caller's path

AGWPE ports used to put the igate path ahead of the caller's path, the
reverse of TNC and KISS ports. `select_transmit_path()` now applies one
order on every port:

1. the caller's path: custom, "DIRECT PATH" or "DEFAULT PATH" (rotation);
2. the igate path (when `use_igate_path` is set and it isn't empty);
3. rotation.

Tests: `agwpe_custom_overrides_igate`, `agwpe_default_overrides_igate`,
`agwpe_direct_overrides_igate`. No current caller noticed the change:
callers that set `use_igate_path` pass no path.

### Q14. Raw (igated) data display line gets our header prepended
**Test:** `quirk_raw_display_gets_our_header`

Raw data (type 1) goes out unchanged, but its display line is
`N7ABC-9>APZTST,:W1AW>APRS:…`. That makes the packet look as if we
originated it, wrapping someone else's header.

### Q15. Local-decode string depends on which output branch ran last
**Tests:** `quirk_decode_string_tnc_form`, `quirk_decode_string_spider_form`,
`quirk_decode_string_raw_spider`

After sending, `output_my_data()` passes a copy of the packet to
`decode_ax25_line()` so it appears on our own map and lists. The string it
passes is whatever `data_txt` last held, which depends on configuration
rather than on the packet:

| Situation | String decoded locally |
|---|---|
| A TNC-type port is configured, x_spider off | `N7ABC-9>APZTST,WIDE1-1,WIDE2-1:<msg>` (TNC log form) |
| x_spider enabled | `N7ABC-9>APZTST,TCPIP*:<msg>` (APRS-IS form) |
| NET-only, x_spider off | `N7ABC-9>APZTST,TCPIP*:<msg>` |
| Raw data, x_spider enabled | `W1AW>APRS:<msg>` (raw line unchanged) |
| Raw data, x_spider off | `N7ABC-9>APZTST,TCPIP*:W1AW>APRS:<msg>` (our header around someone else's packet) |

The local copy can therefore show a different path than was sent, and raw
data is sometimes decoded as our own packet. Any refactor that builds the
decode string in one place changes this table. Decide which row is right
first.

## Both functions

### Q16. TNC log path comes from a port that did not transmit
**Tests:** `quirk_tnc_log_path_from_skipped_port` (in both
`test_output_my_aprs_data` and `test_output_my_data`)

Both functions build a TNC header for every TNC-type port in the loop,
including ports that are down or have transmit off, and keep the last one
for the TNC log. With a working TNC port followed by a transmit-off TNC
port that has a different path, the log records the skipped port's path:

```
sent (port 1):  N7ABC-9>APZTST,WIDE1-1,WIDE2-1:<info>
logged:         N7ABC-9>APZTST,WIDE3-3:<info>    (port 4, transmit off)
```

`output_my_data()` also passes that string to `decode_ax25_line()`, so the
local copy shows the unsent path too (see Q15). The packets on the wire are
correct (`mixed_port_states`). Only the log and the local copy are wrong.

What "correct" means needs a decision: log the last port that actually
transmitted, or one line per transmitting port.

### Q17. Igate path warning raised when the igate path is not used
**Tests:** `quirk_tnc_igate_warns_when_overridden`,
`quirk_agwpe_igate_warns_when_overridden`

With `use_igate_path` set and an igate path configured, `output_my_data()`
checks the igate path and raises the WPUPCFT046 warning if it is
antisocial, even when a caller's path is sent instead. No current caller
reaches this: callers that set `use_igate_path` pass no path.
