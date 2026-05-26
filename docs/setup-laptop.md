# Dronez Laptop Setup

## Assumed Paths

Recommended local path:

```powershell
C:\dev\repos\active\dronez
```

Optional vault path:

```powershell
C:\dev\vaults\AI-Vault\10-Projects\dronez
```

## Clone

```powershell
mkdir C:\dev\repos\active -Force
cd C:\dev\repos\active
git clone https://github.com/mortenlein/dronez.git
cd .\dronez
git checkout feature/experimental
```

## Install

```powershell
npm install
```

## Run

```powershell
npm run dev
```

## Build

```powershell
npm run build
```

## Recommended Git Branch Flow

Use small task branches:

```powershell
git checkout feature/experimental
git pull
git checkout -b task/dronez-pattern-engine-v1
```

After work:

```powershell
npm run build
git status
git add .
git commit -m "Add Pattern Engine v1"
```

## Offline Samples

Target path:

```text
public/samples/cello/
```

Expected starter files:

```text
public/samples/cello/C2.mp3
public/samples/cello/G2.mp3
public/samples/cello/C3.mp3
public/samples/cello/G3.mp3
public/samples/cello/C4.mp3
```

If sample files are not committed, keep a placeholder README in the folder.

## Brevity Setup

From repo root:

```powershell
.\brevity.ps1 init -DevRoot C:\dev
```

If needed:

```powershell
.\brevity.ps1 init --repair -DevRoot C:\dev
```

Create the first task:

```powershell
.\brevity.ps1 task new dronez-pattern-engine-v1 -DevRoot C:\dev
```

Copy the task spec from:

```text
docs/tasks/dronez-pattern-engine-v1.md
```

into the generated Brevity task spec/prompt location.
