A WIN32 window class that lets you create a child window that looks like a
character-mode console. However, it's really just for display, implementing no
other APIs that might be expected from a true console.

# Features

- Sufficiently efficient rendering using Direct2D and DirectWrite to
  practically avoid flashing due to overdraw from a parent window.
- Character buffer management using a few custom window messages.
- Colour management for each character cell.

# Non-Features

- No scrollable character buffer. This has to be implemented by the user.
- No character retrieval. The character buffer is write-only.

# How to Use

Just copy `console.hpp` and `console.cpp` to your project and call
`CreateWindow(Ex)W` with `lpClassName` set to `CONSOLE_WINDOW_CLASS`.

If you want to try out the fake console's look and feel, compile this repo
using cmake and run the resulting executable with no argument.
