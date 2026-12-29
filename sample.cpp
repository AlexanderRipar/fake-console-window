#define UNICODE
#define _UNICODE

#include <cstdint>

#include <windows.h>
#include <strsafe.h>

#include "console.hpp"

static constexpr wchar_t* FONT_NAMES[] = {
	L"consolas",
	L"courier new",
	L"lucida console",
	L"cascadia code",
};

struct MainWindowAttach
{
	HWND console_hwnd;

	HBRUSH background_brush;

	uint32_t cursor_col;
	uint32_t cursor_row;

	uint32_t font_index;
};


static constexpr wchar_t* MAIN_WINDOW_CLASS = L"main-window-class";

__declspec(noreturn) static void error(const wchar_t* format, ...)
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

static LRESULT main_window_fn(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
	MainWindowAttach* attach = reinterpret_cast<MainWindowAttach*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

	switch (msg)
	{
	case WM_CREATE:
	{
		const HWND console_hwnd = CreateWindowExW(
			0,
			CONSOLE_WINDOW_CLASS,
			L"Console",
			WS_CHILD | WS_VISIBLE,
			0, 0, 0, 0,
			hwnd,
			nullptr,
			GetModuleHandleW(nullptr),
			nullptr
		);

		if (console_hwnd == nullptr)
			error(L"CreateWindowExW (console window) failed (0x%X)", GetLastError());

		ConsoleSetFontInfo font_info{};
		font_info.name = FONT_NAMES[0];
		font_info.size = 30;

		SendMessageW(console_hwnd, WM_CONSOLE_SET_FONT, 0, reinterpret_cast<LPARAM>(&font_info));

		const HBRUSH background_brush = CreateSolidBrush(RGB(70, 70, 70));

		if (background_brush == nullptr)
			error(L"CreateSolidBrush failed");

		attach = static_cast<MainWindowAttach*>(malloc(sizeof(MainWindowAttach)));
		attach->console_hwnd = console_hwnd;
		attach->background_brush = background_brush;
		attach->cursor_col = 0;
		attach->cursor_row = 0;
		attach->font_index = 0;

		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<ULONG_PTR>(attach));

		break;
	}

	case WM_DESTROY:
	{
		PostQuitMessage(0);

		return 0;
	}

	case WM_SIZE:
	{
		RECT client_rect;
		if (!GetClientRect(hwnd, &client_rect))
			error(L"GetClientRect failed");

		const int32_t client_width = client_rect.right - client_rect.left;
		const int32_t client_height = client_rect.bottom - client_rect.top;

		const int32_t console_width = client_width - 200 < 0 ? 0 : client_width - 200;
		const int32_t console_height = client_height - 200 < 0 ? 0 : client_height - 200;

		const int32_t console_x = 100;
		const int32_t console_y = 100;

		if (!MoveWindow(attach->console_hwnd, console_x, console_y, console_width, console_height, false))
			error(L"MoveWindow failed");

		if (!InvalidateRect(hwnd, nullptr, false))
			error(L"InvalidateRect failed");

		ConsoleSetBufferSizeInfo info{};
		info.width = console_width;
		info.height = console_height;

		if (wparam != SIZE_MINIMIZED)
			SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_BUFFER_SIZE, CONSOLE_BUFFER_SIZE_BY_DIPS, reinterpret_cast<LPARAM>(&info));

		return 0;
	}

	case WM_PAINT:
	{
		PAINTSTRUCT paint_struct;

		const HDC hdc = BeginPaint(hwnd, &paint_struct);

		if (hdc == nullptr)
			error(L"BeginPaint failed");

		RECT client_rect;

		if (!GetClientRect(hwnd, &client_rect))
			error(L"GetClientRect failed");

		if (FillRect(hdc, &client_rect, attach->background_brush) == 0)
			error(L"FillRect failed");

		if (!EndPaint(hwnd, &paint_struct))
			error(L"EndPaint failed");
	}

	case WM_KEYDOWN:
	{
		const uint32_t prev_cursor_col = attach->cursor_col;
		const uint32_t prev_cursor_row = attach->cursor_row;

		if (wparam == VK_LEFT)
		{
			if (attach->cursor_col != 0)
				attach->cursor_col -= 1;
		}
		else if (wparam == VK_RIGHT)
		{
			attach->cursor_col += 1;
		}
		else if (wparam == VK_UP)
		{
			if (attach->cursor_row != 0)
				attach->cursor_row -= 1;
		}
		else if (wparam == VK_DOWN)
		{
			attach->cursor_row += 1;
		}
		else if (wparam == VK_F2)
		{
			const uint32_t new_font_index = (attach->font_index + 1) % (sizeof(FONT_NAMES) / sizeof(FONT_NAMES[0]));

			attach->font_index = new_font_index;

			ConsoleSetFontInfo font_info{};
			font_info.name = FONT_NAMES[new_font_index];
			font_info.size = 30;

			SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_FONT, 0, reinterpret_cast<LPARAM>(&font_info));

			RECT client_rect;
			if (!GetClientRect(hwnd, &client_rect))
				error(L"GetClientRect failed");

			const int32_t client_width = client_rect.right - client_rect.left;
			const int32_t client_height = client_rect.bottom - client_rect.top;

			const int32_t console_width = client_width - 200 < 0 ? 0 : client_width - 200;
			const int32_t console_height = client_height - 200 < 0 ? 0 : client_height - 200;

			ConsoleSetBufferSizeInfo info{};
			info.width = console_width;
			info.height = console_height;

			if (console_width != 0 && console_height != 0)
				SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_BUFFER_SIZE, CONSOLE_BUFFER_SIZE_BY_DIPS, reinterpret_cast<LPARAM>(&info));

			return 0;
		}
		else
		{
			break;
		}

		ConsoleSetTextInfo cursor_info{};
		cursor_info.col = prev_cursor_col;
		cursor_info.row = prev_cursor_row;
		cursor_info.update_codepoint = false;
		cursor_info.fg_colour = { 255, 255, 255 };
		cursor_info.bg_colour = {   0,   0,   0 };

		SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_TEXT, 0, reinterpret_cast<LPARAM>(&cursor_info));

		cursor_info.col = attach->cursor_col;
		cursor_info.row = attach->cursor_row;

		cursor_info.fg_colour = {   0,   0,   0 };
		cursor_info.bg_colour = { 150, 150, 150 };
		SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_TEXT, 0, reinterpret_cast<LPARAM>(&cursor_info));

		return 0;
	}

	case WM_CHAR:
	{
		ConsoleSetTextInfo char_info{};
		char_info.col = attach->cursor_col;
		char_info.row = attach->cursor_row;

		if (wparam == VK_BACK)
		{
			char_info.codepoint = '\0';

			if (attach->cursor_col != 0)
				attach->cursor_col -= 1;
			else if (attach->cursor_row != 0)
				attach->cursor_row -= 1;
		}
		else if (wparam == VK_RETURN)
		{
			char_info.codepoint = '\0';

			attach->cursor_col = 0;
			attach->cursor_row += 1;
		}
		else
		{
			char_info.codepoint = static_cast<char32_t>(wparam);

			attach->cursor_col += 1;
		}

		SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_TEXT, 0, reinterpret_cast<LPARAM>(&char_info));

		ConsoleSetTextInfo cursor_info{};
		cursor_info.col = attach->cursor_col;
		cursor_info.row = attach->cursor_row;
		cursor_info.update_codepoint = wparam == VK_BACK;
		cursor_info.fg_colour = {   0,   0,   0 };
		cursor_info.bg_colour = { 150, 150, 150 };

		SendMessageW(attach->console_hwnd, WM_CONSOLE_SET_TEXT, 0, reinterpret_cast<LPARAM>(&cursor_info));

		return 0;
	}
}

	return DefWindowProcW(hwnd, msg, wparam, lparam);
}

int WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
	console_init();

	const HINSTANCE hinst = GetModuleHandleW(nullptr);

	const HCURSOR cursor = LoadCursorW(nullptr, reinterpret_cast<const wchar_t*>(IDC_ARROW));

	const HBRUSH main_background_brush = CreateSolidBrush(RGB(70, 70, 70));

	WNDCLASSEXW cls{};
	cls.cbSize = sizeof(cls);
	cls.style = 0;
	cls.lpfnWndProc = &main_window_fn;
	cls.cbClsExtra = 0;
	cls.cbWndExtra = 0;
	cls.hInstance = hinst;
	cls.hIcon = nullptr;
	cls.hCursor = cursor;
	cls.hbrBackground = main_background_brush;
	cls.lpszMenuName = nullptr;
	cls.lpszClassName = MAIN_WINDOW_CLASS;
	cls.hIconSm = nullptr;

	if (RegisterClassExW(&cls) == 0)
		error(L"RegisterClassExW (main window) failed (0x%X)", GetLastError());

	const HWND hwnd = CreateWindowExW(
		0,
		MAIN_WINDOW_CLASS,
		L"Hi there",
		WS_OVERLAPPEDWINDOW | WS_VISIBLE,
		CW_USEDEFAULT, CW_USEDEFAULT,
		CW_USEDEFAULT, CW_USEDEFAULT,
		nullptr,
		nullptr,
		hinst,
		nullptr
	);

	if (hwnd == nullptr)
		error(L"CreateWindowExW (main window) failed (0x%X)", GetLastError());

	while (true)
	{
		MSG msg;

		const int quit = GetMessageW(&msg, nullptr, 0, 0);
		
		if (quit == 0)
			break;

		if (quit == -1)
			error(L"GetMessageW failed (0x%X)", GetLastError());

		(void) TranslateMessage(&msg);

		(void) DispatchMessageW(&msg);
	}

	console_deinit();
}
