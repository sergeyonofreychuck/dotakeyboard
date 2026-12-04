# Contract: `tools/keytest.html`

**Covers**: FR-61, used by AT-06, AT-15 and the NFR-02 host-side check.

- A single file with inline CSS and JS, and no network access: no CDN, fonts or imports.
  Open it from disk (`file://`).
- Works in current Chrome, Firefox and Edge (Windows, Linux), and Safari and Chrome (macOS).

## Behaviour

| Aspect | Rule |
|---|---|
| Capture | `keydown`/`keyup` on `window`, only `event.key` ∈ {`1`, `2`} (also accepts `event.code` `Digit1`/`Digit2`). `preventDefault()` on them so nothing is typed into the page |
| Timestamp | `event.timeStamp` if it is high-resolution, else `performance.now()` |
| Table row | time (ms, 1 decimal), key, `down`/`up`, hold duration (for `up` rows: time since the matching `down`), interval since the previous `down` of the same key (for `down` rows) |
| Autorepeat | `event.repeat === true` rows are marked `repeat`, styled differently, and excluded from all statistics and from "previous down" |
| Statistics | per key, over same-key down→down intervals < 1000 ms: count, min, max, mean, standard deviation (population), each to 0.1 ms |
| Pass hints | per key: count of intervals outside [60, 115] ms (NFR-02, D20) shown in red; hold durations outside 25 ± 15 ms counted. On Windows these hints are not meaningful after an idle pause (KL1) |
| Clear | button resets the table and statistics |
| Copy rows | button copies every table row (repeat rows included) as tab-separated text: a `#` comment line with the date and clock source, a header `# time_ms key event hold_ms since_prev_down_ms note`, then one line per row. Uses the Clipboard API, then `execCommand("copy")`; if both fail or the API does not answer within 2 s, the text is shown in a read-only box for manual copy. Status text reports the outcome. Diagnosis aid for host-side timing (AT-06, NFR-02) |
| Focus | page shows a hint when it does not have keyboard focus |

The pass hints are a convenience. The pass criteria are the AT table in `requirements.md`.
