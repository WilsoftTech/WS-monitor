# UI Visual QA

Checked on 2027-01-01 from real captures of the running window, at 150% scaling on a 1920 × 1200 display. Images are in [screenshots/](screenshots/). Automated input was posted to the app's own window.

**Result: passes at 150% scaling. Other scaling levels are still pending.**

## Results

| Check | Result |
|---|---|
| All ten pages render with live data | Pass |
| Dark and light themes | Pass |
| Progress bars follow card width | Pass; the fixed 340 pt track is gone |
| Two columns when wide, one when narrow | Pass |
| Minimum size (760 × 520 pt) enforced | Pass; a 600 × 400 px request became 1162 × 836 px |
| Minimize and restore | Pass |
| Navigation, sort headers, buttons | 10/10, 10/10 and 12/12 posted clicks registered |
| Process search | Pass; "chrome" filtered 298 rows to 27 |
| Settings survive a restart | Pass |
| Tooltips | Pass |
| Scroll bar: wheel, drag, track click, Home, End, Page Up and Page Down keys | Pass in the dark theme, except Page Up, which has only a unit test. Hidden on a page that fits. Light theme not checked |
| Close button | Clean exit, code 0 |
| UI thread response over 30 s | p50 0.2 ms, p95 0.57 ms, p99 1.45 ms, max 45.5 ms, no timeouts |

## Defects found and fixed

| Defect | Cause | Fix |
|---|---|---|
| One core at 100% while total CPU was 5.2% | Parked cores do not advance their idle counter | Cross-check with user and kernel time |
| Only 5 of 10 clicks on sort headers worked | The tooltip changed the layout under the pointer | Fixed-size wrappers; the whole header cell is clickable |
| "GPU memory used by this app" showed 0 B | Read before the window allocated memory | Read again after the window is running |
| First CPU chart point was a false 0% or 100% | Interval shorter than one clock tick | First delta discarded |
| Settings controls used off-palette greys | Fixed colours in the toolkit control | Own segmented control |
| Search hint looked like typed text | Text colour overrode the hint colour | Hint uses the muted colour |

## Pending

- **100%, 125% and 200% scaling.** Testing them means changing the computer's display setting.
- **Inter and JetBrains Mono.** Neither is installed here, so captures show Windows fallback fonts. They are not bundled.
- **Keyboard-only use and screen readers.** Controls are labelled, but this was not tested.
- **Human acceptance.** These checks do not replace a review by a person.
- **Wilsoft Labs logo.** No original file has been supplied, so the sidebar shows the name as text.
