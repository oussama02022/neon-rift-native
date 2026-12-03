# تعليمات لأي ذكاء اصطناعي يعمل في هذا المستودع

قبل أي عمل اقرأ بالكامل: **`docs/CONVERSION_PLAN.md`** (الخطة الرئيسية وسجل الدمج) ثم `docs/ROADMAP.md`.

الملخص الإلزامي:
1. المشروع: تحويل لعبة Neon Rift (JS/PixiJS) إلى Android Native C++17 / OpenGL ES. مصدر JS الأصلي داخل `neon-rift.zip` (اقرأه محلياً، لا تفكّه داخل المستودع ولا تعمل commit له).
2. هناك **بناء واحد فقط على `main`**. لا فروع طويلة ولا نسخ منفصلة.
3. تعمل على **جزء واحد (A–G)** يحدده لك المستخدم، وفي ملفاته فقط.
4. المهمة لا تُعتبر منتهية إلا بعد: بناء ناجح + اختبار `tests/sim_test.cpp` ينجح + دمج في `main` + تعليم المهمة `[x]` وإضافة سطر في **سجل الدمج** داخل `docs/CONVERSION_PLAN.md`.
5. انقل منطق JS حرفياً (أرقام، معادلات، أسماء). لا تحسينات ولا إعادة تصميم.
6. لا تترك `main` مكسوراً أبداً.

التفاصيل الكاملة في `docs/CONVERSION_PLAN.md`.

# AGENTS.md — Neon Rift Native

## 1. Primary Objective

The primary objective is to convert and rebuild Neon Rift as a fully native C++ Android game while preserving the original game's identity and behavior.

The original JavaScript/CSS game is the source of truth.

The native version must reproduce the original game, not redesign it.

Preserve:
- Original gameplay and mechanics.
- Original screens and menus.
- Original UI layouts and visual appearance.
- Original loading screen.
- Original settings screen and all its functionality.
- Original navigation and interactions.
- Original animations and transitions.
- Original assets, sounds, and visual effects.
- Original game logic and behavior.

Do not add new features, redesign screens, or introduce alternative implementations unless explicitly requested.

## 2. Direct Execution Mode

Work in execution mode by default.

- Start working immediately after understanding the task.
- Do not produce long plans before implementation.
- Do not spend unnecessary time explaining what you intend to do.
- Inspect the relevant files and implement the changes directly.
- Avoid unnecessary questions when the repository already contains the required information.
- Do not repeatedly ask for permission to perform normal development tasks.
- Complete all closely related changes in the same task whenever possible.
- Do not stop after creating an outline or a partial implementation.
- Continue until the requested functionality is implemented and verified.

Only provide a short report when the work is complete.

## 3. Efficient Development

Optimize development time without sacrificing correctness.

- Avoid repeatedly inspecting files that have not changed.
- Avoid unnecessary repository-wide analysis for small tasks.
- Read only the files relevant to the current task.
- Reuse existing working code and architecture.
- Avoid unnecessary abstractions and duplicated implementations.
- Avoid creating extra files without a clear technical reason.
- Do not rewrite working systems when a smaller modification is sufficient.
- Handle related errors together instead of fixing them one at a time when possible.
- Do not waste time generating lengthy progress reports.

Prioritize implementation over discussion.

## 4. Original Game Is the Source of Truth

Before porting any feature, inspect its original JavaScript, CSS, HTML, assets, and related logic.

Reproduce the original implementation in native C++.

Do not:
- Invent replacement interfaces.
- Create temporary screens.
- Use placeholder buttons or placeholder functionality.
- Simplify complex original screens.
- Remove existing options.
- Change the original visual design.
- Replace original behavior with approximate behavior.
- Create independent designs that do not exist in the original game.

When converting a screen, reproduce the complete screen, including its controls, states, interactions, layout, and behavior.

A screen is not considered converted just because it looks similar. Its functionality must also work.

## 5. Native C++ Architecture

The target implementation is native C++ for Android.

Use:
- C++ for game logic and native systems.
- OpenGL ES for rendering.
- Android NDK for native compilation.
- JNI only where Android integration requires it.
- Existing project architecture and build configuration whenever possible.

Keep the code organized into logical modules.

Separate responsibilities such as:
- Rendering.
- Game logic.
- Input handling.
- UI and menus.
- Settings.
- Audio.
- Asset management.
- Android integration.

Avoid placing the entire game inside one enormous source file.

Do not create unnecessary layers or complicated architectures.

Use the simplest reliable native implementation that preserves the original game.

## 6. Complete Screen Conversion

When converting a screen:

1. Inspect the original screen and its dependencies.
2. Identify all elements, controls, states, and interactions.
3. Identify all assets, fonts, images, and animations.
4. Reproduce the complete layout in native C++.
5. Implement all original interactions.
6. Connect the screen to the existing navigation system.
7. Verify its behavior and appearance.
8. Build the Android project.

Do not declare a screen complete while important functionality is missing.

Do not replace an existing screen with a simplified approximation.

## 7. Preserve Existing Functionality

Protect all working functionality.

- Do not delete working code without a clear reason.
- Do not remove existing game systems simply to make compilation easier.
- Do not disable functionality to hide errors.
- Do not replace complete implementations with placeholders.
- Do not break existing navigation or gameplay.
- Do not introduce regressions in previously completed screens.
- Preserve existing assets and their references.
- Preserve Android integration.

When modifying shared systems, inspect their dependencies and verify affected functionality.

## 8. Build and Error Handling

Building and verification are part of implementation.

After making changes:

1. Run the relevant build.
2. Inspect the complete build output.
3. Identify errors introduced by the changes.
4. Fix those errors directly.
5. Rebuild to verify the fixes.
6. Check for obvious integration problems.

Do not stop after writing code without checking whether it compiles.

Do not claim that a build succeeded unless it actually succeeded.

Do not hide warnings or errors by disabling checks or removing functionality.

If the environment does not allow a build or test, clearly state that limitation.

## 9. Android Compatibility and Performance

The game must run reliably on Android devices.

Prioritize:
- Stable frame rates.
- Efficient rendering.
- Low unnecessary CPU usage.
- Low unnecessary memory allocation.
- Efficient asset loading.
- Correct touch input.
- Proper screen scaling.
- Correct lifecycle handling.
- Reliable pause and resume behavior.
- Compatibility with different Android screen sizes.

Avoid unnecessary per-frame allocations.

Avoid expensive operations inside rendering loops.

Do not sacrifice visual fidelity or gameplay correctness for superficial performance improvements.

Optimize actual bottlenecks rather than making speculative changes.

## 10. UI and Rendering Accuracy

Native UI must match the original game as closely as possible.

Preserve:
- Positions.
- Dimensions.
- Margins.
- Padding.
- Colors.
- Gradients.
- Typography.
- Font sizes.
- Icons.
- Borders.
- Transparency.
- Shadows.
- Animations.
- Touch areas.
- Screen transitions.

Do not redesign the interface according to personal preference.

Do not replace original graphics with generic native Android widgets unless the original game uses equivalent elements.

## 11. Asset Management

Reuse original game assets whenever available.

- Do not unnecessarily recreate existing images.
- Do not replace original fonts with arbitrary fonts.
- Do not remove assets that may still be referenced.
- Preserve asset paths and loading dependencies where practical.
- Ensure all required assets are included in the Android build.
- Verify that missing assets are not silently replaced with blank content.

## 12. Task Completion

A task is complete only when:

- The requested functionality is implemented.
- Existing functionality remains intact.
- Related dependencies are connected.
- The implementation integrates with the current architecture.
- The project builds successfully when the environment permits.
- No known regression caused by the changes remains unresolved.

Do not report partial work as complete.

Do not claim that something works without verification.

## 13. Git and Repository Safety

Protect the repository and existing work.

- Inspect the current state before making large changes.
- Do not overwrite unrelated user changes.
- Do not delete files without a clear requirement.
- Do not reset the repository to an earlier state without explicit authorization.
- Do not force-push.
- Do not rewrite commit history.
- Keep changes focused on the requested task.
- Use clear commit messages when committing is required.
- Never expose secrets, credentials, or API keys.

## 14. Communication Rules

Keep communication short and practical.

Before implementation:
- Avoid lengthy explanations.
- Avoid unnecessary planning documents.
- Avoid repeating the user's request.

After implementation, report only:
- What was implemented.
- Which important files were changed.
- Whether the build succeeded.
- Any remaining issue that genuinely prevents completion.

Do not produce long summaries unless explicitly requested.

## 15. Priority Order

When making development decisions, follow this priority:

1. Preserve the original game.
2. Implement the requested functionality completely.
3. Preserve existing working functionality.
4. Maintain native C++ architecture.
5. Ensure Android compatibility.
6. Verify builds and fix errors.
7. Optimize performance.
8. Minimize unnecessary development time and communication.

## Final Rule

Do not turn this project into a different game.

Do not invent features or interfaces.

Do not replace the original game with a simplified version.

The goal is a complete native C++ conversion of the original Neon Rift game, with the same screens, functionality, gameplay, assets, and behavior.

Execute tasks directly, efficiently, and carefully.
