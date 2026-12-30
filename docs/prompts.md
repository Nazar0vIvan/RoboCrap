# Ponytail

Use the ponytail skill for this task. Follow its principles: make the smallest complete change, reuse existing code, avoid overengineering, and preserve correctness, safety

---

# OpenTab

1) Установить:

```
py -m pip install opentab-ai
```

2) Открыть в браузере:

```
py -m opentab web
```

3) Открыть в PowerShell:

```
py -m opentab
```

4. Экспорт сессии OpenTab:

```
cd "$env:USERPROFILE\Downloads"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-Codex-OpenTab-v2.8.ps1" -ProjectPath "E:\Qt\QtProjects\RoboCrap"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-Codex-OpenTab-v2.8.ps1" -ProjectPath "D:\Qt\QtProjects\RoboCrap"
```

---

# RoboCrap-snapshot

Получить RoboCrap-snapshot - НАЧАЛО нового чата ChatGPT:

```
cd "$env:USERPROFILE\Downloads"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-RoboCrapSnapshot.ps1" -ProjectRoot "E:\Qt\QtProjects\RoboCrap" -Initial
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-RoboCrapSnapshot.ps1" -ProjectRoot "D:\Qt\QtProjects\RoboCrap" -Initial
```

Получить RoboCrap-snapshot - ПРОДОЛЖЕНИЕ чата ChatGPT:

```
cd "$env:USERPROFILE\Downloads"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-RoboCrapSnapshot.ps1" -ProjectRoot "E:\Qt\QtProjects\RoboCrap"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Export-RoboCrapSnapshot.ps1" -ProjectRoot "D:\Qt\QtProjects\RoboCrap"
```

Дерево проекта:

```
cd "$env:USERPROFILE\Downloads"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Show-RoboCrapTree.ps1" -ProjectRoot "E:\Qt\QtProjects\RoboCrap"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File ".\Show-RoboCrapTree.ps1" -ProjectRoot "D:\Qt\QtProjects\RoboCrap"
```

---

# CODE OPTIMIZATION PROMPT

Deeply inspect this entire C++17 / Qt 6.8.2 / QML codebase. The project also uses OCCT (OpenCascade Technology), Eigen, and Felgo. I attached my UI requirements UI_reqs_gpt.md for you to understand the application workflow and also attached a UI Figma draft to give you an idea of how the application may look; the Figma draft is only a design direction, not a strict specification.

This is a review-only task. Do not modify, create, delete, rename, move, format, or refactor any files. Do not apply fixes or make code changes. Do not edit the repository in any way. Only inspect the codebase and produce a review with recommendations and proposed changes. Code snippets or pseudocode may be included only as examples of recommended changes, not applied to the project.

Perform a system-level code and architecture review with the goal of identifying improvements to maintainability, modularity, readability, and performance without changing the repository or existing behavior.

Focus especially on:

- Redundant, duplicated, obsolete, or unnecessarily complicated code.
- Poor separation of responsibilities between classes.
- God objects/classes with too many responsibilities.
- Excessive coupling and unclear dependencies.
- Better class boundaries and abstractions.
- Better distribution of responsibilities between C++, Qt/QML, geometry, application logic, UI, and infrastructure layers.
- Opportunities to split large classes/files into smaller cohesive components.
- Project folder/file organization and module boundaries.
- Making each module have one clear responsibility and a minimal public interface.
- Dependency direction and ways to reduce unnecessary dependencies between modules.
- Repeated patterns that should be centralized versus code that should deliberately remain local.
- Ownership, lifetime management, const-correctness, APIs, naming, and general modern C++17 practices.
- Qt-specific architectural issues: QObject usage, signals/slots, models, controllers, QML exposure, and C++/QML boundaries.
- OCCT/Eigen usage that introduces unnecessary conversions, copies, allocations, or architectural coupling.
- Performance problems, but only suggest optimizations when there is a concrete technical reason; do not sacrifice architecture/readability for speculative micro-optimizations.

Do not refactor mechanically. Do not preserve existing architectural conventions merely because they are documented in AGENTS.md. Evaluate whether they still serve the project's goals. Clearly distinguish hard technical constraints from historical/design conventions that can reasonably be changed.

First understand the existing architecture, data flow, dependencies, and responsibilities. Then identify the highest-impact structural problems and their root causes.

For every significant recommendation:

1) Show the concrete problem in the existing code.
2) Explain why it is a problem.
3) Propose the target architecture/design.
4) Specify which classes/files/modules should change.
5) Explain responsibility and dependency changes.
6) Mention important trade-offs or risks.

Prefer simple, explicit architecture over excessive abstractions, design patterns, wrapper layers, or unnecessary interfaces.

Preserve existing behavior and public APIs where reasonable.

Work from large-scale architecture toward individual implementation details.

The final goal is a codebase where responsibilities are clear, modules are cohesive and weakly coupled, dependencies are easy to understand, files/classes remain reasonably small, and future features can be added without increasing architectural complexity.
