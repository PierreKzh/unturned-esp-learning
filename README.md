# Unturned ESP (learning project)

![Screenshot: the box behind a structure, then in the open](docs/screenshot.jpg)

![Demo: a red box follows another player, even behind a structure](docs/demo.gif)

*Recorded on a server with VAC and BattlEye disabled.*

A small C++ project I wrote to learn how a program's memory is laid out and how 3D coordinates end up on a 2D screen. It reads player positions from the game **Unturned** and draws boxes in a transparent overlay window.

> **Educational project only.** It contains no anti-cheat bypass, and it only reads memory: no writing, no code injection. Do not use it online: cheating ruins other players' games, breaks the game's rules and can get your account banned.
>
> Not affiliated with the developer of Unturned. No game files are included.

## What it covers

- Finding a process and the base address of its modules (Toolhelp API)
- Following pointer chains with `ReadProcessMemory`
- Turning world coordinates into screen coordinates with the view matrix and the field of view
- Drawing a transparent, click-through overlay with the Win32 API and GDI

## Contents

| Path | Contents |
|---|---|
| `visualStudio/` | C++ source code and Visual Studio project |
| `CheatTable/` | Cheat Engine tables from my research: player structures, entity list, view matrix |
| `ReClassNet/` | ReClass.NET project with the reconstructed classes |

## Building

Open `visualStudio/UnturnedESP.sln` in Visual Studio 2022 and build in `Release | x64`. No external library is needed.

## Limitations

- The memory offsets are hard-coded for the game version I studied (2025). Any game update can break them.
- The field of view and the resolution must be entered by hand.
- This is a rudimentary prototype and is not maintained.

## License

[MIT](LICENSE)
