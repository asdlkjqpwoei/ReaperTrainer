# Reaper Trainer

Made by Open AI.

A trainer for Reaper developed by Hexage 1.4.2-204, Microsoft Store version.

## Feature

1. Change owned gold.
2. Add or change skill point.
3. Edit your learned skills.
4. Automatically collect dropped moving gold.

## Build requirement

1. Visual Studio 2026 with C++ desktop workload.
2. cmake 4.2 or higher.

## Build

```powershell
cmake --preset vs2026
cmake --build --preset vs2026-debug
cmake --build --preset vs2026-release
```

## Test

### Usage

```powershell
ctest --preset vs2026-debug
ctest --preset vs2026-release
```
