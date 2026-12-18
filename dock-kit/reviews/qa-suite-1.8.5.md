The 1.8.5 version commit has no faults. Both checks should pass at a v1.8.5 tag. I could only read the scripts, not run them.

- **Files PUBLISHING.md names:** `package.json` and `package-lock.json` (both version lines), the plugin `manifest.json`, `assets/manifest.json`, the `README.md` first paragraph and the `docs/ACTIONS.md` example line all hold 1.8.5 (`.0` suffix on the manifests). The same files moved in the 1.8.4 commit (84040ff), so nothing is missing.
- **Profiles:** I unzipped all 14 and compared them with HEAD. The only change in each is `version` going from `1.8.4.0` to `1.8.5.0` in the embedded manifests. The member lists are identical. The byte-size shifts of 1 in `buttons-source-half-v2` and `plus-vj-rig-v1` are only zip compression variation.
- **Nothing else moved:** Staged files outside these are CHANGELOG only. `installer/components.json` Companion stays 1.8.4 and `Info.plist` stays 1.8.4, so they agree. The VJster extension and the standalone VJster plugin are untouched. The base contains pins/playlister-1.9.0.
- **`release-component-versions.mjs`:**
  - Companion 1.8.4 should pass. At tag v1.8.4 the Companion version was 1.8.3, so no earlier release carries 1.8.4 and the script reports "a version no earlier release carries".
  - The VJster extension is 1.8.0 in v1.8.0, v1.8.1, v1.8.3 and v1.8.4, and 1.7.0 before v1.8.0, so the script counts from v1.8.0. `git diff v1.8.0 HEAD -- vjster-extension src/vjster/shared` is empty, so it passes.
- **`check-release-pins.mjs`:** The `## 1.8.5 - 2026-12-18` header matches the script's header pattern. The `###` subsections stay inside the section, which ends at `## 1.8.4`. The only versioned names it can pick up are "Playlister 1.9.0" and "Midi Fadester at 1.8.0". "Midi Fadester at 1.8.0" has the word "at", so the script doesn't read it as a version. The pins are Playlister 1.9.0 (Windows and Mac) and Midi Fadester 1.8.0, so both clear.
- **CHANGELOG entry:** The first line and every version in it are true against `installer/components.json`, the extension manifest and the Mac pins. An empty `## Unreleased` sits above it.

VERDICT: PASS. No faults in the staged 1.8.5 version commit.
