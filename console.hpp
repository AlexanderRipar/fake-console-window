#ifndef CONSOLE_INCLUDE_GUARD
#define CONSOLE_INCLUDE_GUARD

#include <cstdint>

struct alignas(4) ConsoleCodepoint
{
	wchar_t units[2];
};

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

	bool update_codepoint{ true };

	bool update_bg_colour{ true };
	bool update_fg_colour{ true };

	ConsoleCodepoint codepoint;

	ConsoleColour bg_colour{   0,   0,   0 };
	ConsoleColour fg_colour{ 255, 255, 255 };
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

static constexpr uint32_t WM_CONSOLE_SET_TEXT = 0x400 + 42;
static constexpr uint32_t WM_CONSOLE_SET_BUFFER_SIZE = 0x400 + 43;
static constexpr uint32_t WM_CONSOLE_GET_METRICS = 0x400 + 44;

static constexpr uint32_t CONSOLE_BUFFER_SIZE_BY_CELLS = 1;
static constexpr uint32_t CONSOLE_BUFFER_SIZE_BY_EXTENTS = 2;

static constexpr wchar_t* CONSOLE_WINDOW_CLASS = L"console-window-class";

void console_init() noexcept;

void console_deinit() noexcept;

#endif // CONSOLE_INCLUDE_GUARD
