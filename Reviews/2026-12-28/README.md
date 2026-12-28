# Codebase review 2026-12-28

Reviewed commit: `71489aedd996388407fe48f3216de4ea2be20d71` on `origin/main` ("Merge pull request #9", 2026-12-13), the same commit as the 2026-12-14 and 2026-12-21 reviews. Review by reading only; nothing was built.

| Report | Skill | Status |
|---|---|---|
| [code-quality.md](code-quality.md) | `thermo-nuclear-code-quality-review` | Ran |
| [architecture.html](architecture.html), [architecture.md](architecture.md) | `improve-codebase-architecture` | Ran, unattended: all seven candidates written up, no grilling |

Both skills loaded as `anthropic-skills:*`, and the architecture skill also loaded `anthropic-skills:codebase-design` for its vocabulary. The architecture skill's sub-agent exploration step was done inline: the in-scope code is about 7,000 lines, and the Runtime, Tests, example and build files were read in full. The Editor files (unchanged on `main`) were sampled at the cited lines, their includes and their function sizes.

## Branch note

`origin/claude/codebase-review` does not exist on the remote (`git branch -r` lists only `main` and `renderer/experimental`), so this run created it from `origin/main` and no merge was needed. The 2026-12-21 run found the same state, so that run's reports reached the project files but no commit of them is on the remote now.

## Top five findings

1. **`Run` holds a benchmark session inline.** `Application.cpp:16-139` carries warmup, frame numbers, hitch logging, Tracy plots, CSV writes and a pass/fail exit code as loop locals. A run that ends during warmup counts load-time GPU work as in-game and exits 2 (`Application.cpp:130-135`, `FrameStats.cpp:79-84`). Fix: a frame loop plus a measured-run observer (code-quality 1.1, architecture candidate 4).
2. **`BLUEJAY_HEADLESS` still has no code behind it, and the presenter requires Vulkan.** Nothing reads the macro (`CMakeLists.txt:142-144`), and `Window.cpp:48-59` forces the Vulkan driver and fails without a GPU device, so the server build cannot start on a GPU-less machine. Fix: the platform seam with an SDL adapter and a null adapter (code-quality 4.2, architecture candidate 1).
3. **`Window` is the GPU device owner.** It creates the device, owns the framebuffer texture and upload buffer, and records the copy and blit (`Window.cpp:40-62,64-85,100-152`), behind an interface about titles and mouse capture. Step 2 pipelines will need the device. Fix: a `GpuDevice` module (code-quality 1.4, architecture candidate 7).
4. **The frame-order contract is broken on `main`, and nothing tests it.** `Application.h:33` says FixedUpdate runs before Update; `Application.cpp:92-102` does the reverse. The fix PR (#13) was closed without merging on 2026-12-23, and `FixedTimestep` (`Clock.h:29-55`) has no test (`Source/Tests/CMakeLists.txt:2,6,10`). Fix: re-apply the swap and add a fixed-step test (code-quality 3.1 and 8.7, architecture candidate 4).
5. **Three groups of Veil code in the tree cannot compile, and one of them is a broken header.** `Source/Editor` includes headers that exist only as `.backup` files (`WorldEditor.h:5-7`), 14 `.backup` files sit under `Source/Runtime/`, and `Physics.h` closes `namespace Physics2D` after its include guard (`Physics.h:482-483`), so a second include is a syntax error. The Placement panel also stages primitive collider shapes (`PlacementPanel.cpp:108-122`), against the mesh-collider rule. Fix: move them to a legacy folder outside `Source/` (code-quality 8.1 to 8.3, architecture candidate 6).

Runners-up: `FrameStats` zeroes global counters and production and tests use different `Record` overloads (code-quality 1.2, 1.3); the build compiles every module but header-checks only Core, which let SDL into `GPUScope.h` (code-quality 2.2, 4.1); the pyramid in the example ignores the interpolated angle (`SpinningShapes.cpp:77`, code-quality 7.1).

## Changes since 2026-12-21

`origin/main` did not move: no commits since PR #9 on 2026-12-13. On the other branches and PRs: PR #13 ("Restore TheBestNoob's lost fixes", 3 commits, 9 files) was closed without merging on 2026-12-23, so the Update/FixedUpdate swap and the other recovered fixes are still not on `main`. `origin/renderer/experimental` gained two commits (Step 3.8 on 2026-12-23 and Step 3.9 on 2026-12-26, both by TheBestNoob) and is now eleven commits ahead of `main`; it was not reviewed. Nothing was fixed on `main`, so all seven architecture candidates and the structural code-quality findings carry over with the same strengths, re-verified against the code.

New in this report are seven findings in code-quality section 8: the `Physics.h` brace outside its guard, Editor includes that resolve only to `.backup` files, the primitive-collider combo, a 247-line object-browser function, duplicated primitive tables in `Core.h`, an unread held-key list, and the untested fixed-step module. Finding 3.1 is rewritten to record that the fix PR was closed. Architecture candidates 2, 3, 4 and 6 gained evidence from those findings; no candidate changed strength.

## Report check

Every `path:line` citation in the four files was extracted by script, resolved against the `71489ae` tree (none unresolved, none past the end of its file), and the cited lines were printed and read against the claim. That is 288 citations, counted per line or range: 162 in `code-quality.md`, 57 in `architecture.md`, 51 in `architecture.html` and 18 in this README (above this section). Every citation in the HTML also appears in `architecture.md`; the markdown has four more, all extra detail. The seven candidates, their order and their strengths are the same in both architecture files, and the README's top five each point at a section that exists in the reports. The spot checks of line numbers carried over from the 2026-12-21 report (the two `BUTTON_BACK` bindings, the "opt-in" comment, `IsActionDown`) all still hold. What the check corrected in the first drafts of this run:

- Code-quality 8.2 first said `nlohmann` json is outside the vendored set. `Source/ThirdParty/json-3.12.0` exists; only raylib and raymath are missing. The text now says so.
- Code-quality 8.1 first said `WorldEditor.h` includes `Physics.h`. It does not (it includes `SceneManager.h`, `Player.h` and `helpers.h`); the double-include case now names `PhysicsWorld.h`, which does include it.
- Code-quality 3.1 first carried a sentence about input timing that the code did not support; it was removed. Code-quality 1.1 said `Run` "went from 77 to 124 lines" without a reference point; it now names commit `a7ff68c`, where `Run` was 77 lines.
- This README first said `renderer/experimental` gained four commits since last week; `git log` shows two (Step 3.8 and Step 3.9). Its branch note also claimed more than the remote shows and was reduced to what `git branch -r` lists.
- Architecture candidate 6 had a dangling clause after an insertion ("with no CMake target…"); the sentence order was fixed.
