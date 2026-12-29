#ifndef CONSOLE_INCLUDE_GUARD
#define CONSOLE_INCLUDE_GUARD

#include <cstdint>

struct alignas(4) ConsoleColour
{
	union
	{
		struct
		{
			uint8_t r;
			uint8_t g;
			uint8_t b;

			uint8_t unused_;
		};

		uint32_t rgb;
	};
};

struct ConsoleSetTextInfo
{
	uint32_t col;
	uint32_t row;

	bool redraw = true;

	bool update_codepoint = true;

	bool update_bg_colour = true;
	bool update_fg_colour = true;

	char32_t codepoint;

	ConsoleColour bg_colour = ConsoleColour{   0,   0,   0 };
	ConsoleColour fg_colour = ConsoleColour{ 255, 255, 255 };
};

struct ConsoleSetBufferSizeInfo
{
	uint32_t cols;
	uint32_t rows;

	uint32_t width;
	uint32_t height;
};

struct ConsoleGetMetricsInfo
{
	uint32_t cols;
	uint32_t rows;

	uint32_t glyph_width;
	uint32_t glyph_height;
};

struct ConsoleSetFontInfo
{
	const wchar_t* name;

	uint32_t size;
};

struct ConsoleCreateInfo
{
	struct
	{
		uint32_t cols;

		uint32_t rows;
	} buffer;

	ConsoleSetFontInfo font;
};

// Updates a single cell of the console window's character buffer.
//
//   wparam: Unused
//   lparam: Pointer to a readable `ConsoleSetTextInfo`.
//           The cell indicated by `col` and `row` is updated. If the cell is
//           outside the extents of the window's character buffer, no update
//           occurs.
//           The cell's character value is set to the given `codepoint` if
//           `update_codepoint` is `true`. Otherwise the cell's character value
//           is preserved.
//           The cell's background and foreground colours are updated if
//           `update_bg_colour` and `update_fg_colour` are respectively `true`.
//           Otherwise they are preserved.
//           If `redraw` is `true`, the console window is invalidated so that
//           the cell's new contents will be displayed. Otherwise, the new
//           contents are not reflected until the window is invalidated and
//           redrawn by other means. This allows batching multiple text updates
//           into a single redraw.
//   return: 0 on success, 1 if `col` or `row` are outside the extents of the
//           window's character buffer.
static constexpr uint32_t WM_CONSOLE_SET_TEXT = 0x400 + 42;

// Updates the size of the console window's character buffer.
// Existing cells that fit into the new buffer's dimensions are preserved.
// If the updated buffer size exceeds 1024 cells in either dimension, it is
// clipped to 1024 cells.
//
//   wparam: If this is `CONSOLE_BUFFER_SIZE_BY_CELLS`, cols and rows indicate
//           the new size of the buffer.
//           If this is `CONSOLE_BUFFER_SIZE_BY_DIP`, then the size is set to
//           the width and height divided by the console window's glyph width
//           and height, rounded down.
//   lparam: Pointer to a readable and writable `ConsoleSetBufferSizeInfo` that
//           is read depending on `wparam` and then set to the console's
//           updated buffer size (both the new cell- and DIP-size).
//   return: 0 on success, 1 if `wparam` is invalid.
static constexpr uint32_t WM_CONSOLE_SET_BUFFER_SIZE = 0x400 + 43;

// Retrieves the console window's character buffer size as well as the size of
// a single character cell.
//
//   wparam: Unused
//   lparam: Pointer to a writable `ConsoleGetMetricsInfo` that receives the
//           console's metrics.
//   return: 0
static constexpr uint32_t WM_CONSOLE_GET_METRICS = 0x400 + 44;

// Updates the console window's font face.
// The font should be a monospace font. Otherwise, glyphs will not be rendered
// properly.
//
//   wparam: Unused
//   lparam: Pointer to a readable ConsoleSetFontInfo. If `name` is
//           null, the font itself is left unchanged, and only the font size is
//           updated.
//   return: 0 on success, 1 if the requested font could not be loaded.
static constexpr uint32_t WM_CONSOLE_SET_FONT = 0x400 + 45;

// See `WM_CONSOLE_SET_BUFFER_SIZE`.
static constexpr uint32_t CONSOLE_BUFFER_SIZE_BY_CELLS = 1,
                          CONSOLE_BUFFER_SIZE_BY_DIPS  = 2;

// Name used for the window class of console windows. This must only be used
// after `console_init` has been called.
static constexpr wchar_t* CONSOLE_WINDOW_CLASS = L"console-window-class";

// Must be called before the first console window is created.
void console_init() noexcept;

// Frees resources allocated by `console_init`. After this is called, no
// further console windows can be created until `console_init` is called again.
void console_deinit() noexcept;

#endif // CONSOLE_INCLUDE_GUARD
