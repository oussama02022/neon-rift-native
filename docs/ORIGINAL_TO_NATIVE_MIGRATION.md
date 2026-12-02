# Neon Rift Native migration inventory

Source of truth: the supplied `neon-rift.zip` (original web game). Target: this Android C++/OpenGL ES repository.

## Verified original startup and screen structure

- `index.html`: loading screen (`#loadingScreen`) contains `#loadingCanvas`, the multi-ring SVG Neon Rift mark, bolt, title, arena tag, percentage, progress bar and version.
- `index.html`: main menu (`#menu`) contains `#menuCanvas`, corner actions, menu header, continue/endless/story/daily actions, difficulty chip, menu grid and secondary panels.
- `js/main.js`: startup runs staged initialization through 100%, initializes `languageSelectInit()`, starts the game loop, hides loading, then calls `showLanguageSelect()` if no language has been selected, otherwise `menuShow()`.
- `js/systems/i18n.js` and the additional `js/systems/i18n_*.js` files provide the original localization system and language data.
- The original visual system is distributed across `css/base.css`, `css/animations.css`, `css/main-ui.css`, `css/panels.css`, `css/game-screens.css`, `css/icons.css`, `css/polish.css` and other CSS files. These are design/source references, not files to ship as a WebView fallback.

## Native conversion rules

1. No WebView, HTML, CSS or JavaScript runtime in the final UI/game path.
2. Recreate layout, typography, colors, gradients, borders, shadows, icons, animations, spacing, states and touch behavior in C++/OpenGL ES. Preserve original image/audio/font assets as native resources where appropriate.
3. Port behavior as well as appearance: language persistence and RTL/LTR, menu navigation, continue/new game, difficulty, settings, badges, loading stages and transitions.
4. Keep Android locked to portrait. Use a normalized portrait design coordinate system and scale/anchor rules so the same composition is retained across device sizes and aspect ratios.
5. Do not delete or replace original gameplay systems while migrating. Port each JavaScript subsystem and its data/configuration to C++ and validate it against the original behavior.

## Migration status

- Android manifest currently declares `android:screenOrientation="portrait"`.
- The current `native-lib.cpp` is a gameplay prototype with primitive GL rendering. It does not yet implement the original loading screen, language selector or main menu.
- This inventory is a migration checklist, not a claim that the conversion is complete. Each screen/system must be implemented and tested before it can be marked complete.


## Current implementation checkpoint (2026-12-01)

- Added `native_frontend.cpp`: C++ owns the loading, language-selection and main-menu screen state, layout, animation timing, hit testing, and drawing commands.
- Added `NativeFrontendView.kt`: a thin Android view bridge that forwards the Android Canvas to C++ and returns native touch actions. It contains no HTML, CSS or JavaScript.
- `MainActivity.kt` now starts through the native frontend and persists the selected language.
- CMake compiles the frontend source into the existing native library.
- Added/updated the Android GitHub Actions workflow to build the `native-portrait-ui` branch.
- The screen artwork is an initial native reconstruction based on the supplied HTML/CSS, not yet a pixel-identical port. The current C++ frontend uses Android Canvas drawing commands through JNI; the gameplay prototype continues to use OpenGL ES. Converting the frontend drawing backend to OpenGL ES, matching all CSS details and animations, porting every menu action/panel, and comparing device screenshots remain outstanding.
- The language picker includes the 12 language codes/names from the original i18n source. Native translations and text layout still need full verification for all 12 languages, especially RTL and font shaping.

## Checkpoint: merged line (claude/merged-native-lines)

Built on top of `claude/boss-patterns` (nothing removed). Added from the parallel `phase-1-engine-core` work:

- `biome.h`: the 5 original biomes (rift, volcanic, frozen, toxic, void), switching every 10 waves with a 1.2 s colour transition and flash. The renderer tints the backdrop gradient, nebula and stars, and draws a per-biome landmark (planet/sun/moon/black hole) and drifting/rising/falling/pulsing/orbiting motes.
- Screen effects: shake on damage/kills/boss death, red damage and low-HP vignette, level-up ring, boss-death flash.
- Temporary powers from the original: pierce, lifesteal, explosive, homing, regen, xpboost (30 s, +10 s per `duration` upgrade; level resets when the timer ends), with Arabic/English card texts.
- Tests for biome selection and each temporary power.

Still to port: perks, nuke, upgrade rarities, remaining i18n languages for upgrade cards, on-screen timers for temporary powers.

The older `phase-1-engine-core` branch (PR #1) is kept as a reference implementation; it uses a different (arena-based) core and was not merged textually.
