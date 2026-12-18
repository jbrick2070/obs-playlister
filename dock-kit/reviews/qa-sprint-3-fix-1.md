I read the staged diff against the Sprint 3 card, R-DOCK-7 to R-DOCK-10, R-STD-1 to R-STD-9 and the earlier QA note. I ran nothing: no build, no tests, no local DejaVu measurement.

**One fault, minor: the card's "log it" is not done.**
- **Where:** `dock-kit/RUN-LOG.md`. The diff stages no entry. A grep of the file finds no mention of `Dock.Next` or of the Italian `Dock.Previous` change.
- **What the card says:** the "If something doesn't fit" paragraph says to shorten a language's `Dock.*` text and *log it*, and to give a reused pill text a new `Dock.*` key in all 13 files. This fix does both (Italian `Dock.Previous` "Precedente" → "Indietro"; new `Dock.Next` in 13 files).
- **What goes wrong:** the reason for the new key and the shorter Italian text is recorded only in the commit message. The same slip appeared in the earlier QA's point 3. If the Round 2 entry is written after CI, add the Linux/DejaVu measurements and these two deviations to it.

**Checked, no fault:**
- **Layout feedback loop:** none.
  - `refit()` restarts from 9 pt on every call, so a pill can grow back after it shrank.
  - `sizeHint()` and `minimumSizeHint()` use fixed fonts (9 pt and 6.5 pt), not the current font. A `setFont` in `resizeEvent` therefore cannot change the widths the layout asks for.
  - `QPushButton::sizeHint().height()` does follow the current font, but the style sheet's `min-height` (`2 * kPillRadius - 4`) bounds it. The width stays the same, so `resizeEvent` fires at most once more and `refit` finds nothing to change.
- **Style sheet versus `setFont`:** `panelStyleSheet()` sets no `font` property, so the explicit pill font is kept.
- **Hidden or unlaid-out pills:** one that has not been laid out yet (default width of about 100 px) shrinks briefly, then `resizeEvent` restores it.
- **Text changes:** `setPillText` calls `updateGeometry()` and `refit()`, so Play and Pause stay fitted.
- **`static_cast<DockPill *>` in `setPillText`:** every pill comes from `makePill`, which now does `new DockPill`. No other `QPushButton` is created in the file.
- **Ownership:** `DockPill` has no members and no `Q_OBJECT`. Pills are parented through the grid layout, as before.
- **Locale files:** `Dock.Next` is in all 13 files, its fallback in the `.cpp` matches `en-US.ini`, and the tooltip still uses `PlaylistNext`. Properties still shows the reused keys, as the card requires. The Italian change touches a `Dock.*` key, which the card allows.
- **Test:** `checkPillsFit` measures `pill->fontMetrics()`, which is the font after the refit, so it tests what is drawn. `g_cut` collects every failure, then `REQUIRE(g_cut == 0)` fails the run. The 320 px panel-width check, with and without the notice, is kept.
- **R-STD-1, 3 and 7:** no BOM or width issues are visible in the diff. The change is covered by `test-dock-view`.

VERDICT: PASS WITH ONE MINOR NOTE. There are no code faults. The only open item is the RUN-LOG entry for the `Dock.Next` and Italian `Dock.Previous` deviations, which can go in with the Round 2 entry after CI.
