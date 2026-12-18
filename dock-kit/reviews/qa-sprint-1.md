One real fault, and it's minor. I found nothing wrong in correctness, threading, ownership or requirement coverage.

**1. R-STD-3: a comment is over the 120-column limit.**
- **Where:** `src/core/dock-model.c:127`, the comment above the `double` return in `pl_dock_progress`: `/* below the duration, so the product fits whenever the duration does in 53 bits; a double keeps any larger one */`.
- **Steps:** Expand the tab with `.clang-format`'s `TabWidth: 8`. The line is 122 columns, against a `ColumnLimit` of 120.
- **What goes wrong:** clang-format's comment reflow would re-wrap it, so CI's format job fails. R-STD-3 says to fix that in a formatting-only follow-up commit. Re-wrapping the comment before the commit avoids the red job.

I checked these and they hold:
- **Appendix A:** the ten R-DOCK rows in REQUIREMENTS.md match Appendix A.
- **Card steps:** steps 1–18 and the six harness checks are all present, with `remove_source()` moved into the new step.
- **Revision bumps:** `mark_list_changed` is in the six places the card names and nowhere else. `item_pending` can only change through `apply_snapshot`, which bumps.
- **List lock:** the new functions do no logging or signals under the list lock. `signal_media_next` and the stale log run after the unlock.
- **Memory:** `pl_dock_read_now` frees nothing twice. `bfree(NULL)` is safe when `with_status` is false.
- **Edge cases:** `pl_dock_time_format` handles `INT64_MIN`, and the expected string in the test is right. `pl_dock_lines_build` has no `place` overflow.

VERDICT: one fault, a 122-column comment at `src/core/dock-model.c:127` that fails the R-STD-3 format check. Re-wrap it and Sprint 1 is clean.
