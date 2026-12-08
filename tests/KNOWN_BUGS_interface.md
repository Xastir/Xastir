# Known bugs and pinned quirks in interface.c transmit paths

The regression suite for `output_my_aprs_data()` and `output_my_data()`
found two kinds of questionable behavior. Neither is fixed, because the
suite's job is to pin current behavior before the refactor described in
`src/interface-refactor.md`.

- **Bugs** (this part) are clearly wrong: memory errors, or packets that
  break the APRS / AGWPE specs. Each has an expected-fail `bug_*` test that
  asserts the correct behavior (`AT_XFAIL_IF`), and a ready-to-file GitHub
  issue below. Bug 5 is the exception: it is in `db.c`, outside the code
  these tests can run, so it has no test.
- **Quirks** ([second part](#pinned-quirks)) are inconsistent or surprising
  but not clearly wrong, or their correct form needs a design decision first.
  Each has a `quirk_*` test that pins today's exact behavior, so a refactor
  can't change it by accident. They have no issue text yet.

| # | Bug | Expected-fail test | Reachable today? |
|---|-----|--------------------|------------------|
| 1 | `send_agwpe_packet()` overflows a stack buffer on oversized 'V' frames | `test_interface_encoders bug_agwpe_v_frame_overflow` | Yes, but rarely |
| 2 | AGWPE "DIRECT PATH" sends a 'V' frame with one empty via | `test_output_my_data bug_agwpe_direct_path_m_frame` | Yes |
| 3 | Raw (type 1) data on a KISS port uses an uninitialized path | `test_output_my_data bug_raw_kiss_uninitialized_path` | No current caller |
| 4 | Compressed weather posits put the wind in the text instead of the `cs` bytes | `test_output_my_aprs_data bug_wx_compressed_wind_in_cs` | Yes |
| 5 | `relay_digipeat()` (db.c) sends AGWPE digipeats to the wrong radio port | None ([why](#how-it-was-verified)) | Only by editing the config file |

Run them with:

```sh
cd tests && ./testsuite -k bug -v
```

They should show as `expected failure`. If one reports `UNEXPECTED PASS`,
the bug has been fixed. To retire a bug:

1. Delete its `AT_XFAIL_IF([true])` line.
2. Rename the test from `bug_*` to a normal name, in both the `.c` table
   and the `.at` file.
3. Remove its section from this file.
4. Some bugs also have a test that pins today's wrong bytes; update or
   delete it in the same change:
   - bug 2: `quirk_agwpe_direct_sends_empty_via`
   - bug 4: `wx_compressed` and `wx_zulu_compressed`

Line numbers below refer to `src/interface.c` and `src/db.c` at commit
`6fe028c3`.

---

## Bug 1: stack buffer overflow in `send_agwpe_packet()` for oversized 'V' frames

### Details

`send_agwpe_packet()` builds the frame in a local buffer:

```c
unsigned char output_string[512+agwpe_header_size];   // 548 bytes, line 390
```

It checks the size of the data twice:

- **On entry** (line 397), `if (length > 512) return;` checks the info
  length on its own.
- **In the 'V' (via) branch**, it first writes the via count byte and
  10 bytes per via. It then copies the info field straight after them
  (line 661):

  ```c
  strncpy((char *)(&output_string[nvia * 10 + 36 + 1]), (char *)Data, length);
  ```

  Only after that copy does it check the combined size (line 669):

  ```c
  data_length = length + nvia * 10 + 1;
  if ( data_length > 512 ) return;
  ```

The data starts at offset `37 + 10*nvia`. So any `length` above
`511 - 10*nvia` writes past the end of `output_string`. The overrun is up to
81 bytes (8 vias and 512 bytes of data). `strncpy()` always writes exactly
`length` bytes, padding with NULs, so the full overrun happens even when the
data is shorter. The frame is then thrown away, so nothing visibly goes wrong
until the stack corruption bites.

On macOS the fortified `strncpy()` aborts the program. On builds without
`_FORTIFY_SOURCE` the stack is corrupted silently.

### When it happens

Any caller that sends an AGWPE packet with a digipeater path when
`info length + 1 + 10 × (number of vias)` is over 512 bytes. Normal
messages and position reports are far below that. A long raw string (for
example a long weather or status string, up to `MAX_LINE_SIZE` = 512 bytes)
sent with a multi-hop path can reach it.

### How the test detects it

`bug_agwpe_v_frame_overflow` passes a valid, readable 512-byte info
buffer with 8 vias (1 + 80 + 512 = 593 bytes of data field). The call runs
in a forked child:

- **Buggy code** copies the data before checking the size and writes 81
  bytes past the end of its stack buffer. The compiler's stack protector,
  on by default in gcc and clang, aborts the child (SIGABRT).
- **Fixed code** stays inside its buffer and sends nothing, so the child
  exits cleanly. A fix may read the input in any order; only writing out
  of bounds or sending the frame fails the test.

If the test is built without a stack protector it skips (exit 77), because
the overflow could then go unnoticed and look like a pass.

### Suggested fix

Move the combined-size check before the `strncpy()`:

```c
data_length = length + ((int)output_string[agwpe_header_size]) * 10 + 1;
if (data_length > 512)
  return;
memcpy(&output_string[agwpe_header_size + 1 + nvia * 10], Data, length);
```

Using `memcpy()` instead of `strncpy()` also fixes the "stops at the first
null byte" problem the existing comments already mention.

### GitHub issue

**Title:** Stack buffer overflow in send_agwpe_packet() when a 'V' frame exceeds 512 bytes

**Body:**

> `send_agwpe_packet()` (src/interface.c) copies the info field into its
> 548-byte stack buffer `output_string[]` *before* it checks that the 'V'
> frame's data (1 via-count byte + 10 bytes per via + info) fits in
> 512 bytes.
>
> ```c
> strncpy((char *)(&output_string[nvia*10 + 36 + 1]), (char *)Data, length);  // copy first
> data_length = length + nvia*10 + 1;
> if ( data_length > 512 ) return;                                         // check after
> ```
>
> The only earlier check is `length > 512`, which ignores the vias. With
> N vias, any info longer than `511 - 10*N` bytes overruns the buffer by up
> to 81 bytes. `strncpy()` pads with NULs to `length`, so the overrun
> happens even for short strings. The frame is then dropped, so the
> corruption is silent. Builds with `_FORTIFY_SOURCE` (e.g. macOS) abort
> instead.
>
> **To reproduce:** call `send_agwpe_packet(port, 0, '\0', "N0CALL",
> "APX", "WIDE1-1,WIDE2-1", data, 502)`. This is covered by the
> expected-fail test `test_interface_encoders bug_agwpe_v_frame_overflow`.
>
> **Expected:** the oversized frame is rejected without touching the
> buffer.
>
> **Suggested fix:** compute `data_length` and return before copying.
> Use `memcpy()` rather than `strncpy()` for the binary data field.
>
> Found by the interface.c regression suite (tests/KNOWN_BUGS_interface.md, bug 1).

---

## Bug 2: AGWPE "DIRECT PATH" sends a 'V' frame with one empty via

### Details

In `output_my_data()`, the AGWPE branch handles `path == "DIRECT PATH"` by
setting `path_txt[0] = '\0'` (around line 8390). The code is marked
`// TEST THIS TO SEE IF IT WORKS ON AGWPE TO HAVE NO PATH`. It then
always passes `path_txt` to `send_agwpe_packet()` (line 8427).

`send_agwpe_packet()` only builds an 'M' (unproto, no vias) frame when
`Path == NULL`. Given a non-NULL empty string, it builds a 'V' frame with:

```
data[0]      = 0x01           via count 1
data[1..10]  = 00 00 ... 00   one empty callsign slot
data[11..]   = info
```

The AGWPE API defines 'V' frames as carrying 1–8 real via callsigns, and an
empty callsign isn't a valid AX.25 address. Depending on the AGWPE version
or the compatible server (Dire Wolf, ldsped, UZ7HO SoundModem…), this frame
is either:

- rejected,
- sent with a blank digipeater field, which produces an invalid AX.25
  frame, or
- treated as having no vias.

What the user asked for ("send direct, no digipeaters") isn't reliably
what goes over the air.

KISS and command-mode TNC ports handle "DIRECT PATH" correctly: no
digipeaters, and `UNPROTO <tocall>` without `VIA`.

### When it happens

Sending a message or query with the path set to "DIRECT PATH" (Send
Message dialog, `messages_gui.c`) while an AGWPE interface is enabled for
transmit.

### How the test detects it

`bug_agwpe_direct_path_m_frame` sends a message with "DIRECT PATH" on an
AGWPE port. It expects one valid 'M' frame whose DataLen equals the message
length. The strict AGWPE decoder in `tests/aprs_wire.c` rejects the current
frame ("via 1 '' is not a valid callsign").

`quirk_agwpe_direct_sends_empty_via` pins today's exact bytes. Delete it
when this is fixed.

### Suggested fix

In the AGWPE branch of `output_my_data()`, pass `NULL` when the path is
empty:

```c
send_agwpe_packet(port, ..., path_txt[0] ? (unsigned char *)path_txt : NULL, ...);
```

An alternative is to make `send_agwpe_packet()` treat `Path[0] == '\0'` like
`Path == NULL`. That would also protect the other callers.

### GitHub issue

**Title:** AGWPE: "DIRECT PATH" sends a 'V' frame with an empty via instead of an 'M' frame

**Body:**

> When a message is sent with path "DIRECT PATH" on an AGWPE interface,
> `output_my_data()` sets `path_txt` to an empty string and passes it to
> `send_agwpe_packet()`. That function only builds an 'M' (no-via) frame
> when `Path == NULL`. For an empty non-NULL path it builds a 'V' frame
> with via count 1 and a 10-byte all-NUL callsign:
>
> ```
> 'V' frame, DataLen = 11 + len(info)
> 01 | 00 00 00 00 00 00 00 00 00 00 | :WB7XYZ   :Hello{01
> ```
>
> An empty callsign isn't a valid AX.25 digipeater. Depending on the AGWPE
> implementation, the packet is dropped, sent with a blank digipeater, or
> sent direct. The source already has a note:
> `// TEST THIS TO SEE IF IT WORKS ON AGWPE TO HAVE NO PATH`.
> KISS and TNC ports handle DIRECT PATH correctly.
>
> **To reproduce:** enable an AGWPE interface and send a message with
> path "DIRECT PATH". This is covered by the expected-fail test
> `test_output_my_data bug_agwpe_direct_path_m_frame`.
>
> **Expected:** an AGWPE 'M' frame (unproto, no vias) whose data is exactly
> the info field.
>
> **Suggested fix:** pass `NULL` as the path to `send_agwpe_packet()` when
> `path_txt` is empty, or treat an empty path as NULL inside
> `send_agwpe_packet()`.
>
> Found by the interface.c regression suite (tests/KNOWN_BUGS_interface.md, bug 2).

---

## Bug 3: raw (type 1) data on a KISS port uses an uninitialized path

### Details

`output_my_data()` declares `char path_txt[MAX_LINE_SIZE+5];` (line 8020)
without initializing it. `path_txt` is only filled in by the
`if (type == 0)` block, which builds the TNC headers. For `type == 1` (raw
data, "probably igating something", line 8315) that block is skipped.

The KISS branch then calls:

```c
send_ax25_frame(port, my_callsign, VERSIONFRM, path_txt, data_txt);   // line 8343
```

so the AX.25 digipeater list is built from whatever bytes were on the
stack. That is undefined behavior, with two consequences:

- **Garbage on the air.** The transmitted frame can carry random
  digipeater callsigns, or too many of them.
- **A second overflow.** `send_ax25_frame()` copies each comma-separated
  path element into `unsigned char temp[15]` with no bounds check. A
  garbage token of 15 or more characters overflows that buffer too.

The AGWPE branch isn't affected, because it picks its own path. Command-mode
TNC ports aren't affected either, because they write raw data without a
header.

### When it happens

No current caller reaches it. The only `type == 1` caller
(`igate.c`, RF→Internet gating) passes only `DEVICE_NET_STREAM` ports.
It's a latent bug: any future caller that sends raw data to all ports
(`incoming_port == -1`) or to a KISS port triggers it. One example would be
gating third-party traffic to RF through `output_my_data(..., 1, ...)`.

### How the test detects it

Undefined behavior can't be tested directly, so
`bug_raw_kiss_uninitialized_path` makes it repeatable:

1. Just before calling `output_my_data()` from the same stack frame, it
   fills the stack with the repeating string `"BAD,BAD,…,BAD\0"`
   (`h_poison_stack()` in `interface_harness.c`).
2. It repeats this at every alignment of the pattern. That guarantees
   `path_txt` holds pattern bytes rather than happening to start on the NUL.
3. It then requires one valid AX.25 UI frame whose path is either empty or
   the port's unproto path, and whose info field is the raw data unchanged.

Today the frame comes out with "BAD" digipeaters, or with more than 8 of
them, and fails to decode.

### Suggested fix

Initialize `path_txt[0] = '\0';` at the top of `output_my_data()`, next to
`data_txt_save[0] = '\0';`. Then decide deliberately what path raw frames
should use on KISS ports: no path, or `select_unproto_path(port)` as the
AGWPE branch does. The test accepts either.

### GitHub issue

**Title:** output_my_data(): raw (type 1) packets on KISS ports are sent with an uninitialized digipeater path

**Body:**

> In `output_my_data()` (src/interface.c), `path_txt` is a local array that
> only gets filled in when `type == 0`. For raw data (`type == 1`) the KISS
> branch still calls
> `send_ax25_frame(port, my_callsign, VERSIONFRM, path_txt, data_txt)`.
> The digipeater field of the transmitted AX.25 frame is therefore built
> from uninitialized stack memory. That is undefined behavior: the frame
> can carry random digipeaters. A path element of 15 or more characters
> also overflows `temp[15]` in `send_ax25_frame()`.
>
> No current caller hits this: the only `type == 1` caller, igate.c,
> sends to NET_STREAM ports only. Any new caller that sends raw data to
> all ports, or to a KISS port, would.
>
> **To reproduce:** call `output_my_data("}W1AW>APRS,TCPIP,N0CALL*::...",
> -1, 1, 0, 0, NULL)` with a KISS TNC enabled. This is covered by the
> expected-fail test `test_output_my_data bug_raw_kiss_uninitialized_path`,
> which pre-fills the stack so the garbage path is reproducible.
>
> **Expected:** the frame uses a path Xastir chose (none, or the port's
> unproto path), never leftover stack contents.
>
> **Suggested fix:** set `path_txt[0] = '\0';` at the start of
> `output_my_data()`, and decide explicitly which path raw frames should use
> on KISS ports.
>
> Found by the interface.c regression suite (tests/KNOWN_BUGS_interface.md, bug 3).

---

## Bug 4: compressed weather posits put the wind in the text instead of the `cs` bytes

### Details

Station types 4 (position + weather) and 5 (timestamped position + weather)
build the posit the same way when compressed:

1. `my_pos` is built by `compress_posit()` from the station's **own**
   course and speed (`my_last_course`, `my_last_speed`) and PHG (line 7471).
2. The weather string from `wx_tx_data1()` is appended unchanged. That
   string starts with the uncompressed wind field `ddd/sss` (case 4 around
   line 7650; case 5 around line 7708).

For wind 090° at 5 and a parked station, the info field is:

```
!/6RF_/L&x_   090/005g010t072r000p000P000h55b10132
           ^^^ csT blank, wind sent as text
```

APRS101 ch.12 ("Complete Weather Report Format — with Compressed Lat/Long
position") carries the wind direction and speed in the compressed `cs`
bytes, with the weather data starting at the gust field:

```
!/6RF_/L&x_<c><s><T>g010t072r000p000P000h55b10132
            c = wind direction / 4 + 33   ('7' for 090)
            s = log(knots + 1) / log(1.08) + 33
            T = compression type byte
```

How the current form goes wrong depends on the station:

- **Not moving:** `csT` is blank, so a decoder following the spec finds no
  wind. The leading `090/005` is then unexpected text in the weather data.
- **Moving** (`my_last_course` / `my_last_speed` non-zero): `cs` holds the
  vehicle's course and speed, and decoders report them as the wind.

The PHG range encoding (`c = '{'`) can also end up in `cs` for a weather
station with PHG set.

Uncompressed weather posits are correct: there the wind goes in the
CSE/SPD slot, which is where the `ddd/sss` text already lands.

### When it happens

Every compressed beacon from a station configured as "position + WX" or
"timestamped position + WX", with weather data available.

### How the test detects it

`bug_wx_compressed_wind_in_cs` sends a type 4 compressed posit with wind
090/005. It then decodes the info field with the strict validator in
`tests/aprs_wire.c`, and requires all of the following:

- `cs` holds course/speed data;
- the course is about 90° (the encoding has 4° steps);
- the speed is about 5;
- the weather text after `csT` is exactly `g010t072r000p000P000h55b10132`.

Today it fails because `cs` is blank.

`wx_compressed` and `wx_zulu_compressed` pin today's bytes and must be
updated in the same change as the fix.

### Suggested fix

In cases 4 and 5 of `output_my_aprs_data()`, when `transmit_compressed_posit`
is set and the weather string starts with `ddd/sss`:

1. Rebuild `my_pos` with `compress_posit(..., wind_dir, wind_speed, "")`.
2. Drop the first 7 characters of the weather string.

Units need a deliberate decision: `cs` speed is defined in knots, while the
APRS weather wind field is in mph. Moving the value into `cs` should
convert it.

### GitHub issue

**Title:** Compressed weather beacons send the wind as text instead of in the compressed cs bytes (APRS101 ch.12)

**Body:**

> With "Compressed posits" enabled and station type "position + WX"
> (types 4 and 5), `output_my_aprs_data()` compresses the position using the
> station's own course/speed/PHG. It then appends the weather string
> unchanged, wind field included:
>
> ```
> !/6RF_/L&x_   090/005g010t072r000p000P000h55b10132
> ```
>
> APRS101 chapter 12 ("Complete Weather Report Format — with Compressed
> Lat/Long position") puts the wind direction and speed in the compressed
> `cs` bytes, with the weather data following `csT` and starting at
> `g` (gust). As sent today:
>
> - a parked station's `csT` is blank, so spec-following decoders see no
>   wind and an unexpected `090/005` in the weather data;
> - a moving station's `cs` holds its vehicle course and speed, which
>   decoders show as the wind.
>
> Uncompressed weather posits are fine: their wind sits in the CSE/SPD slot.
>
> **To reproduce:** enable compressed posits, set the station type to
> position + WX with a weather source connected, and look at the
> transmitted packet. This is covered by the expected-fail test
> `test_output_my_aprs_data bug_wx_compressed_wind_in_cs`.
>
> **Expected:** `!/YYYYXXXX_csT` + `gXXXtXXX...`, with `c`/`s` encoding the
> wind direction and speed (APRS101 ch.9 encoding; knots).
>
> **Suggested fix:** for compressed WX posits, compress the position with
> the wind direction/speed (converted to knots), not the station's motion
> or PHG, and drop the leading `ddd/sss` from the weather text.
>
> Found by the interface.c regression suite (tests/KNOWN_BUGS_interface.md, bug 4).

---

## Bug 5: `relay_digipeat()` sends AGWPE digipeats to the wrong radio port

Found while reviewing the AGWPE radio-port checks. This bug is in `db.c`,
not `interface.c`, so the regression suite cannot test it (see
[How it was verified](#how-it-was-verified)).

### Details

An AGWPE interface stores its radio port in
`devices[port].device_host_filter_string`, a text field reused from the
APRS-IS filter. The AGWPE configuration dialog's "Radio Port" field writes
it, and the user numbers ports from 1, as AGWPE's own port list does
("Port1", "Port2").

The AGWPE frame header numbers radio ports from 0. Its Port field is
`{0=Port1,1=Port2,…}` for the 'M' and 'V' unproto frames ([AGWPE]). So
every caller of `send_agwpe_packet()` must pass the configured number
minus 1. Both live callers in `interface.c` do:

```c
atoi(devices[port].device_host_filter_string) - 1, // AGWPE RadioPort   lines 7814, 8423
```

`relay_digipeat()` in `db.c` does not:

```c
send_agwpe_packet(port, // Xastir interface port
                  atoi(devices[port].device_host_filter_string), // AGWPE RadioPort   line 16393
```

So a digipeated packet goes to the radio port after the one configured.
On a one-radio AGWPE setup (Radio Port "1") it is sent to AGWPE port 1,
which doesn't exist; on a two-radio setup it goes out on the wrong radio.
Xastir's own beacons and messages from the same interface go to the right
port.

### History

The off-by-one is a leftover from a numbering change:

- April 2003, commit `299bde67` ("Setting up for relay digipeating using
  AGWPE interfaces. Untested."): adds the `db.c` call with
  `atoi(device_host_filter_string)`, the same form every AGWPE call used
  until 2004, when the dialog's default Radio Port was still `"0"`.
- August 2004, commit `cbce30e5` ("Fixes for AGWPE"): switches the radio
  port to 1-based numbering. It changes the dialog default from `"0"` to
  `"1"` and every `send_agwpe_packet()` call in `interface.c` to
  `atoi(...) - 1`. It doesn't touch `db.c`.

### When it happens

Rarely. `relay_digipeat()` only acts on an interface whose
`relay_digipeat` setting is 1 (it also needs transmit enabled for the
interface and globally). For AGWPE interfaces the GUI keeps that setting
off:

- The "relay digipeat" toggle in the AGWPE dialog is always greyed out
  (`interface_gui.c` lines 8204 and 8240, with the comment "Keep this
  statement until we get relay digipeating functional for this
  interface").
- Pressing OK in that dialog forces `devices[AGWPE_port].relay_digipeat = 0`
  (line 7592).

The config file loader doesn't know about that restriction. `xa_config.c`
reads `DEVICEn_RELAY_DIGIPEAT` for every interface type with a default of
**1** (line 2246, `get_int(name, 0, 1, 1)`). So an AGWPE interface relay
digipeats if:

- the user edits `xastir.cnf` to set it to 1, or
- the key is missing from a hand-written or edited config file, and the
  AGWPE dialog has not been saved since.

Anyone turning on relay digipeating for AGWPE, for example by re-enabling
the toggle, would hit this immediately.

### How it was verified

- **The spec:** the AGWPE TCP/IP API tutorial (LU7DID and SV2AGW, [AGWPE])
  gives the header Port field as `[0..n]`, with Port 2 sent as `0x01`, and
  the 'M' and 'V' tables say "Port to send the unproto frame thru
  {0=Port1,1=Port2,…}".
- **The code:** every other live AGWPE call subtracts 1 (`interface.c`
  lines 7814 and 8423), and the suite checks that mapping:
  `agwpe_radio_port` configures Radio Port `"3"` and expects 2 in the frame
  header, for both `output_my_aprs_data()` and `output_my_data()`.
- **The history:** the 2004 commit above changed the numbering everywhere
  except `db.c`.
- **Not verified:** no run against a real AGWPE. The rest of the AGWPE
  branch of `relay_digipeat()` was marked "Untested" when written and may
  have other problems.

There is no expected-fail test. `relay_digipeat()` is in `db.c`, and the
only test program that links `db.c` (`test_db`) stubs the interface layer
with untyped placeholders (`void *devices = NULL;`, a no-argument
`send_agwpe_packet`). Testing it needs a real `devices[]` table and a
recording `send_agwpe_packet()`, i.e. a harness for `db.c` like the one
`interface_harness.c` provides for `interface.c`.

### Suggested fix

Subtract 1 in `relay_digipeat()`, as the `interface.c` callers do:

```c
atoi(devices[port].device_host_filter_string) - 1, // AGWPE RadioPort
```

Better, add one helper, such as `agwpe_radio_port(int port)`, and use it at
all three call sites so they can't drift apart again.

### GitHub issue

**Title:** relay_digipeat(): AGWPE digipeats are sent to the wrong radio port (off by one)

**Body:**

> `relay_digipeat()` in src/db.c passes
> `atoi(devices[port].device_host_filter_string)` as the AGWPE radio port.
> The "Radio Port" setting is 1-based, but the AGWPE header's Port field is
> 0-based (`{0=Port1,1=Port2,…}` in the AGWPE TCP/IP API). The transmit
> calls in src/interface.c (`output_my_aprs_data()`, `output_my_data()`)
> correctly pass `atoi(...) - 1`.
>
> As a result, digipeated packets go to the radio port after the configured
> one: a nonexistent port on a single-radio setup, or the wrong radio on a
> multi-radio setup.
>
> History: the db.c call was added in 2003 (299bde67, "Untested."). In 2004
> cbce30e5 switched the Radio Port setting to 1-based and added `- 1` to
> every call in interface.c, but not to db.c.
>
> Reachability is limited: the AGWPE dialog greys out the relay-digipeat
> toggle and saves it as 0. But xa_config.c loads `DEVICEn_RELAY_DIGIPEAT`
> for every interface type with a default of 1, so a hand-edited config can
> enable it.
>
> **Expected:** with Radio Port "1", digipeated frames use AGWPE port 0,
> like the station's own beacons.
>
> **Suggested fix:** use `atoi(devices[port].device_host_filter_string) - 1`
> in relay_digipeat(), ideally via one shared helper for all AGWPE callers.
>
> Found while reviewing the interface.c regression suite
> (tests/KNOWN_BUGS_interface.md, bug 5).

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
| C1 `select_transmit_path()`: igate path always wins | Q10, Q11, Q12 |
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

### Q11. TNC and KISS ports: a caller's path beats the igate path
**Tests:** `quirk_tnc_custom_overrides_igate`, `quirk_tnc_default_overrides_igate`

On command-mode TNC and KISS ports, which share this code, the precedence
is:

1. a custom path from the caller, or "DEFAULT PATH" (rotation);
2. the igate path (when `use_igate_path` is set and it isn't empty);
3. rotation.

"DIRECT PATH" also beats the igate path (`tnc_direct_overrides_igate`, not
a quirk test). This is the opposite of AGWPE (Q12).

### Q12. AGWPE ports: the igate path beats a caller's path
**Test:** `quirk_agwpe_igate_overrides_custom`

The AGWPE branch selects its path separately. Its precedence is:

1. the igate path;
2. "DEFAULT PATH" / "DIRECT PATH" / custom;
3. rotation.

The same call can therefore go out via different paths on a TNC port and
an AGWPE port. Proposed helper C1 adopts the AGWPE order for every port,
which would change Q11.

### Q13. AGWPE "DIRECT PATH" bytes
**Test:** `quirk_agwpe_direct_sends_empty_via`

This test pins the exact bytes of **bug 2** above (a 'V' frame with one
empty via). Delete it when bug 2 is fixed.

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
**Test:** `quirk_tnc_igate_warns_when_overridden`

With `use_igate_path` set and an igate path configured, `output_my_data()`
checks the igate path and raises the WPUPCFT046 warning if it is
antisocial, even when a caller's path is sent instead. No current caller
reaches this: callers that set `use_igate_path` pass no path.
