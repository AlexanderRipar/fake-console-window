#include "console.hpp"

#include <atomic>
#include <windows.h>
#include <strsafe.h>

static std::atomic<uint32_t> g_console_class_atom{ 0 };

struct ConsoleWindow
{
	HWND parent;

	HFONT font;

	uint32_t glyph_width;
	uint32_t glyph_height;

	uint32_t cols;
	uint32_t rows;

	ConsoleCodepoint* codepoints;

	ConsoleColour* bg_colours;

	ConsoleColour* fg_colours;
};

__declspec(noreturn) static void error(const wchar_t* format, ...) noexcept
{
	wchar_t buf[4096];

	va_list args;

	va_start(args, format);

	if (FAILED(StringCbVPrintfW(buf, sizeof(buf), format, args)))
	{
		const wchar_t FALLBACK_MSG[] = L"Could not format error message";

		memcpy(buf, FALLBACK_MSG, sizeof(FALLBACK_MSG));
	}

	MessageBoxW(nullptr, buf, L"An Error Occurred", MB_OK);

	exit(1);
}

static LRESULT console_window_fn(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
	ConsoleWindow* attach = reinterpret_cast<ConsoleWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

	switch (msg)
	{
	case WM_CREATE:
	{
		const HFONT font = CreateFontW(0, 0, 0, 0, FW_NORMAL, false, false, false, ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"consolas");

		if (font == nullptr)
			error(L"CreateFontW (consolas) failed");

		const HDC screen_hdc = GetDC(nullptr);
		const HDC memory_hdc = CreateCompatibleDC(screen_hdc);

		SelectObject(memory_hdc, font);

		TEXTMETRICW metrics;

		if (!GetTextMetricsW(memory_hdc, &metrics))
			error(L"GetTextMetricsW failed");

		DeleteDC(memory_hdc);
		ReleaseDC(nullptr, screen_hdc);

		const HBRUSH default_brush = CreateSolidBrush(RGB(0, 0, 0));

		if (default_brush == nullptr)
			error(L"CreateSolidBrush failed");

		attach = static_cast<ConsoleWindow*>(malloc(sizeof(*attach)));
		attach->parent = hwnd;
		attach->font = font;
		attach->glyph_width = metrics.tmAveCharWidth + 1;
		attach->glyph_height = metrics.tmHeight;
		attach->cols = 0;
		attach->rows = 0;
		attach->codepoints = nullptr;
		attach->bg_colours = nullptr;
		attach->fg_colours = nullptr;

		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<ULONG_PTR>(attach));

		break;
	}

	case WM_DESTROY:
	{
		free(attach->codepoints);

		free(attach);

		if (!DeleteObject(attach->font))
			error(L"DeleteObject (font) failed");

		return 0;
	}

	case WM_PAINT:
	{
		const int32_t glyph_width = attach->glyph_width;
		const int32_t glyph_height = attach->glyph_height;

		RECT client_rect{};
		GetClientRect(hwnd, &client_rect);

		PAINTSTRUCT paint_struct;

		const HDC hdc = BeginPaint(hwnd, &paint_struct);

		const RECT update_rect = paint_struct.rcPaint;

		const HGDIOBJ reset_font = SelectObject(hdc, attach->font);
		const UINT reset_text_align = SetTextAlign(hdc, TA_LEFT | TA_TOP);
		const COLORREF reset_text_color = GetTextColor(hdc);
		const COLORREF reset_background_colour = GetBkColor(hdc);
		const int32_t reset_background_mode = SetBkMode(hdc, OPAQUE);

		const uint32_t text_rows = attach->rows;
		const uint32_t text_cols = attach->cols;

		const ConsoleCodepoint* const codepoints = attach->codepoints;
		const ConsoleColour* const bg_colours = attach->bg_colours;
		const ConsoleColour* const fg_colours = attach->fg_colours;

		const int32_t glyph_widths[2] = { glyph_width, glyph_width };

		const uint32_t last_updated_col = static_cast<uint32_t>(update_rect.right - client_rect.left + glyph_width - 1) / static_cast<uint32_t>(glyph_width);
		const uint32_t last_updated_row = static_cast<uint32_t>(update_rect.bottom - client_rect.top + glyph_height - 1) / static_cast<uint32_t>(glyph_height) + 1;

		const uint32_t first_col = static_cast<uint32_t>(update_rect.left - client_rect.left) / static_cast<uint32_t>(glyph_width);
		const uint32_t first_row = static_cast<uint32_t>(update_rect.top - client_rect.top) / static_cast<uint32_t>(glyph_height);

		const uint32_t last_col = last_updated_col < text_cols ? last_updated_col : text_cols;
		const uint32_t last_row = last_updated_row < text_rows ? last_updated_row : text_rows;

		uint32_t prev_bg_colour = ~static_cast<uint32_t>(0);
		uint32_t prev_fg_colour = ~static_cast<uint32_t>(0);

		if (first_row != last_row && first_col != last_col)
		{
			const uint32_t index = first_col + first_row * text_cols;

			prev_bg_colour = bg_colours[index].rgb;
			prev_fg_colour = fg_colours[index].rgb;

			SetBkColor(hdc, prev_bg_colour);
			SetTextColor(hdc, prev_fg_colour);
		}

		for (uint32_t row = first_row; row != last_row; ++row)
		{
			for (uint32_t col = first_col; col != last_col; ++col)
			{
				const uint32_t index = col + row * text_cols;

				const ConsoleCodepoint* const codepoint = codepoints + index;

				const uint32_t bg_colour = bg_colours[index].rgb;
				const uint32_t fg_colour = fg_colours[index].rgb;

				if (bg_colour != prev_bg_colour)
				{
					SetBkColor(hdc, bg_colour);

					prev_bg_colour = bg_colour;
				}

				if (fg_colour != prev_fg_colour)
				{
					SetTextColor(hdc, fg_colour);

					prev_fg_colour = fg_colour;
				}

				const int32_t x = client_rect.left + static_cast<int32_t>(col) * glyph_width;
				const int32_t y = client_rect.top + static_cast<int32_t>(row) * glyph_height;

				const RECT cell_rect{ x, y, x + glyph_width, y + glyph_height };

				if (!ExtTextOutW(hdc, x, y, ETO_CLIPPED | ETO_OPAQUE, &cell_rect, codepoint->units, codepoint->units[1] == L'\0' ? 1 : 2, glyph_widths))
					error(L"ExtTextOutW failed");
			}
		}

		SetBkMode(hdc, reset_background_mode);
		SetBkColor(hdc, reset_background_colour);
		SetTextColor(hdc, reset_text_color);
		SetTextAlign(hdc, reset_text_align);
		SelectObject(hdc, reset_font);

		EndPaint(hwnd, &paint_struct);

		return 0;
	}

	case WM_CONSOLE_SET_TEXT:
	{
		const ConsoleSetTextInfo* const info = reinterpret_cast<const ConsoleSetTextInfo*>(lparam);

		const uint32_t col = info->col;
		const uint32_t row = info->row;

		if (col >= attach->cols)
			return 1;

		if (row >= attach->rows)
			return 1;

		const uint32_t index = col + row * attach->cols;

		if (info->update_codepoint)
			attach->codepoints[index] = info->codepoint;

		if (info->update_bg_colour)
			attach->bg_colours[index] = info->bg_colour;

		if (info->update_fg_colour)
			attach->fg_colours[index] = info->fg_colour;

		const int32_t glyph_width = static_cast<int32_t>(attach->glyph_width);
		const int32_t glyph_height = static_cast<int32_t>(attach->glyph_height);

		const int32_t x = static_cast<int32_t>(col) * glyph_width;
		const int32_t y = static_cast<int32_t>(row) * glyph_height;

		const RECT updated_rect{ x, y, x + glyph_width, y + glyph_height };

		if (!InvalidateRect(hwnd, &updated_rect, false))
			error(L"InvalidateRect failed");

		return 0;
	}

	case WM_CONSOLE_SET_BUFFER_SIZE:
	{
		ConsoleSetBufferSizeInfo* const info = reinterpret_cast<ConsoleSetBufferSizeInfo*>(lparam);

		uint32_t new_cols;
		uint32_t new_rows;

		if (wparam == CONSOLE_BUFFER_SIZE_BY_CELLS)
		{
			new_cols = info->cols;
			new_rows = info->rows;
		}
		else if (wparam == CONSOLE_BUFFER_SIZE_BY_EXTENTS)
		{
			new_cols = info->width / attach->glyph_width;
			new_rows = info->height / attach->glyph_height;
		}
		else
		{
			return 1;
		}

		if (new_cols > 1024)
			new_cols = 1024;

		if (new_rows > 1024)
			new_rows = 1024;

		if (new_cols == attach->cols && new_rows == attach->rows)
		{
			info->cols = new_cols;
			info->rows = new_rows;
			info->width = new_cols * attach->glyph_width;
			info->height = new_rows * attach->glyph_height;

			return 0;
		}

		const uint64_t capacity = new_cols * new_rows;

		const uint64_t codepoints_size = capacity * sizeof(attach->codepoints);
		const uint64_t fg_colours_size = capacity * sizeof(attach->fg_colours);
		const uint64_t bg_colours_size = capacity * sizeof(attach->bg_colours);

		char* const allocation = static_cast<char*>(malloc(codepoints_size + fg_colours_size + bg_colours_size));

		memset(allocation, 0, codepoints_size + fg_colours_size + bg_colours_size);

		ConsoleCodepoint* const new_codepoints = reinterpret_cast<ConsoleCodepoint*>(allocation);
		ConsoleColour* const new_fg_colours = reinterpret_cast<ConsoleColour*>(allocation + codepoints_size);
		ConsoleColour* const new_bg_colours = reinterpret_cast<ConsoleColour*>(allocation + codepoints_size + fg_colours_size);

		const uint32_t preserved_cols = new_cols < attach->cols ? new_cols : attach->cols;
		const uint32_t preserved_rows = new_rows < attach->rows ? new_rows : attach->rows;

		const uint32_t old_cols = attach->cols;

		const ConsoleCodepoint* const old_codepoints = attach->codepoints;
		const ConsoleColour* const old_fg_colours = attach->fg_colours;
		const ConsoleColour* const old_bg_colours = attach->bg_colours;

		for (uint32_t row = 0; row != preserved_rows; ++row)
		{
			for (uint32_t col = 0; col != preserved_cols; ++col)
			{
				const uint32_t new_index = col + row * new_cols;
				const uint32_t old_index = col + row * old_cols;

				new_codepoints[new_index] = old_codepoints[old_index];
				new_fg_colours[new_index] = old_fg_colours[old_index];
				new_bg_colours[new_index] = old_bg_colours[old_index];
			}
		}

		free(attach->codepoints);

		attach->cols = new_cols;
		attach->rows = new_rows;
		attach->codepoints = new_codepoints;
		attach->fg_colours = new_fg_colours;
		attach->bg_colours = new_bg_colours;

		info->cols = new_cols;
		info->rows = new_rows;
		info->width = new_cols * attach->glyph_width;
		info->height = new_rows * attach->glyph_height;

		return 0;
	}

	case WM_CONSOLE_GET_METRICS:
	{
		ConsoleGetMetricsInfo* const info = reinterpret_cast<ConsoleGetMetricsInfo*>(lparam);
		info->cols = attach->cols;
		info->rows = attach->rows;
		info->glyph_width = attach->glyph_width;
		info->glyph_height = attach->glyph_height;

		return 0;
	}
	}

	return DefWindowProcW(hwnd, msg, wparam, lparam);
}

void console_init() noexcept
{
	const HINSTANCE hinst = GetModuleHandleW(nullptr);

	const HCURSOR cursor = LoadCursorW(nullptr, reinterpret_cast<const wchar_t*>(IDC_ARROW));

	const HBRUSH background_brush = CreateSolidBrush(RGB(0, 0, 0));

	WNDCLASSEXW cls{};
	cls.cbSize = sizeof(cls);
	cls.style = 0;
	cls.lpfnWndProc = &console_window_fn;
	cls.cbClsExtra = 0;
	cls.cbWndExtra = 0;
	cls.hInstance = hinst;
	cls.hIcon = nullptr;
	cls.hCursor = cursor;
	cls.hbrBackground = background_brush;
	cls.lpszMenuName = nullptr;
	cls.lpszClassName = CONSOLE_WINDOW_CLASS;
	cls.hIconSm = nullptr;

	if (RegisterClassExW(&cls) == 0)
		error(L"RegisterClassExW (main window) failed (0x%X)", GetLastError());
}

void console_deinit() noexcept
{
	const HINSTANCE hinst = GetModuleHandleW(nullptr);

	if (!UnregisterClassW(CONSOLE_WINDOW_CLASS, hinst))
		error(L"UnregisterClassW failed (0x%X)", GetLastError());
}
