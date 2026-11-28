# VITREX.exe

A **visual demo, not malware**, inspired by the screen-tunnel and glitch aesthetic of classic GDI programs. It snapshots the primary monitor into memory, animates that snapshot in its own fullscreen window using GDI, and plays synthesized bytebeat. It exits after 90 seconds or when you press **Escape** (while the window is focused). Alt+F4 also closes it. Two opt-in warnings appear before the demo begins.

**Photosensitivity warning:** flashing visuals can trigger seizures and may cause eye strain, headaches, or discomfort. People with epilepsy or sensitivity to flashing images should not run or watch it. Lower the volume before starting. No claim is made that it causes blindness. Video creators should warn viewers before showing footage, too.

It does not intentionally modify files, the registry, boot sectors, other applications, or system settings; it does not need administrator privileges or access the network. Like any program it cannot guarantee zero risk, so save your work first. Protected content may not appear in the screenshot. Only the primary monitor is shown. The desktop image is kept in memory, not written to disk.

## Download / build

GitHub Actions builds a single standalone Windows executable, `VITREX.exe`, and uploads it in the `VITREX-windows` artifact on the workflow run page (GitHub login may be required to download artifacts). Built with MSVC on Windows: `cl /O2 /MT src\main.c /Fe:VITREX.exe /link /SUBSYSTEM:WINDOWS`.

## Inspiration and research

- [MEMZ](https://malwiki.org/index_title-MEMZ.html) combined screenshot feedback/tunnel and icon effects with genuinely destructive behavior. VITREX borrows the aesthetic, **not** the destructive parts.
- [Chorume](https://github.com/ArTicZera/GDI-Trojan.Win32.Chorume) describes GDI effects, bytebeat, and separate destructive and non-destructive variants. VITREX is an independent implementation, not a copy of either variant.
