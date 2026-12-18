No real faults in the 13 locale lines.

- **Source of truth:** `git diff --cached` changes one line per file, the Playlister transport text at line 515 of each `docs/help-src/locales/<lang>.json`. Each file adds exactly one sentence.
- **JSON:** all 13 files parse.
- **Placeholders:** `{{ui:obsDocks}}` is in each added sentence once, with its `**` markers balanced. No other placeholder was touched. `obsDocks` exists in every locale's `ui` table at line 21. It resolves to OBS's own menu word: Docks, Paneles, Pannelli, ドック, 독, Док-панели, Paneller, 停靠窗口, 停駐視窗, and so on. `tests/fixtures/obs-labels.json` carries it as `Basic.MainMenu.Docks`, so `obsLabelDrift` checks it per language.
- **Literal "Playlister":** `Dock.Title="Playlister"` in all 13 `data/locale/*.ini` files, so the untranslated menu entry is correct everywhere.
- **Claims against the README "Playlist panel" section:** the path Docks → Playlister, "what plays and what comes next" and "same buttons" (Previous, Play/Pause, Next, Stop and others) all match. Nothing goes beyond what the panel does.
- **Language check:** meaning matches English in every language. Grammar is right, including Korean 을 after 독 and 를 after Playlister. Wording follows the existing Fadester Desk sentence at line 463 (zh-CN and zh-TW use 点按/按一下 there too).
- **Tests:** `npm run check:help` exits 0 ("13 languages, every page, link and picture"). The five help test files pass: 5 files, 88 tests.

Weak wording, not a fault: `tr.json:515` says "neyin oynadığını" (oynamak is "play" for games), and "aynı düğmelerle gösterir" can read as "shows it with the same buttons". Something like "çalan/oynatılan öğeyi ve sıradakini gösterir; düğmeler aynıdır" would be more natural. It is safe to ship as is.

**Companion version:** yes, it forces a raise. PUBLISHING.md ("Version numbers at a release") lists `docs/help-src/` as a Fadester Companion trigger. The job `scripts/release-component-versions.mjs` stops a tag that changes Companion code without raising `components.companion.version`.

Release 1.8.5 shipped Companion 1.8.4, and this change touches `docs/help-src/`. The next release therefore needs a new number (1.8.5 or higher) in `installer/components.json` and in `tourbox/macos/panel/Info.plist`. The Store "What's new" text in 13 languages and the CHANGELOG line follow, per step 4 of that section.

VERDICT: PASS — no faults in the 13 added sentences; the checks pass; the next release must raise Companion above 1.8.4.
