#include "console.hpp"

#include <windows.h>
#undef GetGlyphIndices

#include <atomic>

#include <strsafe.h>
#include <d2d1.h>
#include <dwrite.h>

#pragma comment(lib, "D2d1.lib")
#pragma comment(lib, "Dwrite.lib")

static constexpr uint32_t PRELOADED_GLYPH_INDEX_COUNT = 128;

struct ConsoleWindow
{
	HWND parent;

	ID2D1Factory* d2d_factory;

	IDWriteFactory* dwrite_factory;

	IDWriteFontFace* font_face;

	ID2D1HwndRenderTarget* render_target;

	ID2D1SolidColorBrush* bg_brush;
	ID2D1SolidColorBrush* fg_brush;

	uint32_t glyph_width;
	uint32_t glyph_height;

	float glyph_descent;

	uint32_t cols;
	uint32_t rows;

	uint16_t* glyph_indices;

	ConsoleColour* bg_colours;

	ConsoleColour* fg_colours;

	uint16_t ascii_glyph_indices[PRELOADED_GLYPH_INDEX_COUNT];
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


static void init_hwnd_render_target(ConsoleWindow* attach, HWND hwnd, RECT client_rect) noexcept
{
	if (attach->render_target != nullptr)
		attach->render_target->Release();

	if (attach->bg_brush != nullptr)
		attach->bg_brush->Release();

	if (attach->fg_brush != nullptr)
		attach->fg_brush->Release();

	D2D1_RENDER_TARGET_PROPERTIES render_target_props{};
	render_target_props.type = D2D1_RENDER_TARGET_TYPE_DEFAULT;
	render_target_props.pixelFormat.format = DXGI_FORMAT_UNKNOWN;
	render_target_props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_UNKNOWN;
	render_target_props.dpiX = 0.0F;
	render_target_props.dpiY = 0.0F;
	render_target_props.usage = D2D1_RENDER_TARGET_USAGE_NONE;
	render_target_props.minLevel = D2D1_FEATURE_LEVEL_DEFAULT;

	D2D1_HWND_RENDER_TARGET_PROPERTIES hwnd_render_target_props{};
	hwnd_render_target_props.hwnd = hwnd;
	hwnd_render_target_props.pixelSize.width = client_rect.right - client_rect.left;
	hwnd_render_target_props.pixelSize.height = client_rect.bottom - client_rect.top;
	hwnd_render_target_props.presentOptions = D2D1_PRESENT_OPTIONS_NONE;

	ID2D1HwndRenderTarget* render_target;
	HRESULT hr = attach->d2d_factory->CreateHwndRenderTarget(render_target_props, hwnd_render_target_props, &render_target);

	if (hr != S_OK)
		error(L"ID2D1Factory->CreateHwndRenderTarget failed (0x%X)", hr);

	ID2D1SolidColorBrush* fg_brush;
	hr = render_target->CreateSolidColorBrush(D2D1_COLOR_F{}, &fg_brush);

	if (hr != S_OK)
		error(L"ID2D1HwndRenderTarget->CreateSolidColorBrush failed (0x%X)", hr);

	ID2D1SolidColorBrush* bg_brush;
	hr = render_target->CreateSolidColorBrush(D2D1_COLOR_F{}, &bg_brush);

	if (hr != S_OK)
		error(L"ID2D1HwndRenderTarget->CreateSolidColorBrush failed (0x%X)", hr);

	attach->render_target = render_target;
	attach->fg_brush = fg_brush;
	attach->bg_brush = bg_brush;
}

static LRESULT console_window_fn(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
	static constexpr uint32_t FONT_POINT_SIZE = 20;

	ConsoleWindow* attach = reinterpret_cast<ConsoleWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

	switch (msg)
	{
	case WM_CREATE:
	{
		attach = static_cast<ConsoleWindow*>(malloc(sizeof(*attach)));

		ID2D1Factory* d2d_factory;
		HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &d2d_factory);

		if (hr != S_OK)
			error(L"D2D1CreateFactory failed (0x%X)", hr);

		IDWriteFactory* dwrite_factory;
		hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_ISOLATED, __uuidof(dwrite_factory), reinterpret_cast<IUnknown**>(&dwrite_factory));

		if (hr != S_OK)
			error(L"DWriteCreateFactory failed (0x%X)", hr);

		IDWriteFontCollection* fonts;
		hr = dwrite_factory->GetSystemFontCollection(&fonts);

		if (hr != S_OK)
			error(L"IDWriteFactory->GetSystemFontCollection failed (0x%X)", hr);

		const wchar_t* const font_name = L"consolas";

		UINT font_index;
		BOOL font_exists;
		hr = fonts->FindFamilyName(font_name, &font_index, &font_exists);

		if (hr != S_OK)
			error(L"IDWriteFontCollection->FindFamilyName failed (0x%X)", hr);

		if (!font_exists)
			error(L"IDWriteFontCollection->FindFamilyName could not find %s", font_name);

		IDWriteFontFamily* font_family;
		hr = fonts->GetFontFamily(font_index, &font_family);

		if (hr != S_OK)
			error(L"IDWriteFontCollection->GetFontFamily failed (0x%X)", hr);

		IDWriteFont* font;
		hr = font_family->GetFirstMatchingFont(DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font);

		if (hr != S_OK)
			error(L"IDWriteFontFamily->GetFirstMatchingFont failed (0x%X)", hr);

		IDWriteFontFace* font_face;
		hr = font->CreateFontFace(&font_face);

		if (hr != S_OK)
			error(L"IDWriteFont->CreateFontFace failed (0x%X)", hr);

		uint32_t ascii_codepoints[PRELOADED_GLYPH_INDEX_COUNT];

		for (uint32_t i = 0; i != PRELOADED_GLYPH_INDEX_COUNT; ++i)
			ascii_codepoints[i] = i;

		hr = font_face->GetGlyphIndices(ascii_codepoints, PRELOADED_GLYPH_INDEX_COUNT, attach->ascii_glyph_indices);

		if (hr != S_OK)
			error(L"IDWriteFontFace->GetGlyphIndicesW failed (0x%X)", hr);

		DWRITE_GLYPH_METRICS glyph_metrics;
		hr = font_face->GetDesignGlyphMetrics(attach->ascii_glyph_indices + 'E', 1, &glyph_metrics);

		DWRITE_FONT_METRICS font_metrics;
		font_face->GetMetrics(&font_metrics);

		if (hr != S_OK)
			error(L"IDWriteFontFace->GetDesignGlyphMetrics failed (0x%X)", hr);

		font->Release();
		font_family->Release();
		fonts->Release();

		attach->parent = hwnd;
		attach->d2d_factory = d2d_factory;
		attach->dwrite_factory = dwrite_factory;
		attach->font_face = font_face;
		attach->render_target = nullptr;                       // Lazily initialized.
		attach->bg_brush = nullptr;                            // Lazily initialized.
		attach->fg_brush = nullptr;                            // Lazily initialized.
		attach->glyph_width = 2 + (glyph_metrics.advanceWidth * FONT_POINT_SIZE + font_metrics.designUnitsPerEm - 1) / font_metrics.designUnitsPerEm;
		attach->glyph_height = 2 + (glyph_metrics.advanceHeight * FONT_POINT_SIZE + font_metrics.designUnitsPerEm - 1) / font_metrics.designUnitsPerEm;
		attach->glyph_descent = static_cast<float>(font_metrics.descent * FONT_POINT_SIZE) / static_cast<float>(font_metrics.designUnitsPerEm);
		attach->cols = 0;
		attach->rows = 0;
		attach->glyph_indices = nullptr;
		attach->bg_colours = nullptr;
		attach->fg_colours = nullptr;

		SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<ULONG_PTR>(attach));

		break;
	}

	case WM_DESTROY:
	{
		attach->d2d_factory->Release();
		attach->dwrite_factory->Release();
		attach->font_face->Release();
		
		if (attach->render_target != nullptr)
			attach->render_target->Release();

		if (attach->bg_brush != nullptr)
			attach->bg_brush->Release();

		if (attach->fg_brush != nullptr)
			attach->fg_brush->Release();

		// codepoints, fg_colours and bg_colours are one allocation.
		free(attach->glyph_indices);

		free(attach);

		return 0;
	}

	case WM_ERASEBKGND:
	{
		return 0;
	}

	case WM_SIZE:
	{
		RECT client_rect{};
		if (!GetClientRect(hwnd, &client_rect))
			error(L"GetClientRect failed");

		init_hwnd_render_target(attach, hwnd, client_rect);
		
		InvalidateRect(hwnd, nullptr, 0);

		return 0;
	}

	case WM_PAINT:
	{
		const int32_t glyph_width = attach->glyph_width;
		const int32_t glyph_height = attach->glyph_height;

		const float glyph_descent = attach->glyph_descent;

		RECT client_rect{};
		if (!GetClientRect(hwnd, &client_rect))
			error(L"GetClientRect failed");

		const uint32_t text_rows = attach->rows;
		const uint32_t text_cols = attach->cols;

		const uint16_t* const glyph_indices = attach->glyph_indices;
		const ConsoleColour* const bg_colours = attach->bg_colours;
		const ConsoleColour* const fg_colours = attach->fg_colours;

		const uint16_t empty_glyph_index = attach->ascii_glyph_indices[' '];

		const float glyph_advance = static_cast<float>(glyph_width);

		const DWRITE_GLYPH_OFFSET glyph_offset{ 0.0F, 0.0F };

		DWRITE_GLYPH_RUN glyph_run{};
		glyph_run.fontFace = attach->font_face;
		glyph_run.fontEmSize = static_cast<float>(FONT_POINT_SIZE);
		glyph_run.glyphCount = 1;
		glyph_run.glyphAdvances = &glyph_advance;
		glyph_run.glyphOffsets = &glyph_offset;
		glyph_run.isSideways = false;
		glyph_run.bidiLevel = 0;

		// Retry loop for D2DERR_RECREATE_TARGET
		while (true)
		{
			// Lazily initialize the render target and brush.
			// The former is necessary since doing so in WM_CREATE would lead to a
			// zero-sized render target that would immediately need to be
			// discarded, while the brush needs to be recreated alongside the
			// render target anyways.
			if (attach->render_target == nullptr)
				init_hwnd_render_target(attach, hwnd, client_rect);

			ID2D1RenderTarget* const render_target = attach->render_target;

			ID2D1SolidColorBrush* const bg_brush = attach->bg_brush;
			ID2D1SolidColorBrush* const fg_brush = attach->fg_brush;

			render_target->BeginDraw();

			render_target->Clear(D2D1_COLOR_F{ 0.0F, 0.0F, 0.0F, 1.0F });

			ConsoleColour prev_bg_colour{};
			prev_bg_colour.unused_ = 1;

			ConsoleColour prev_fg_colour{};
			prev_fg_colour.unused_ = 1;

			for (uint32_t row = 0; row != text_rows; ++row)
			{
				const uint32_t row_index = row * text_cols;

				for (uint32_t col = 0; col != text_cols; ++col)
				{
					const float x = static_cast<float>(col * glyph_width);
					const float y = static_cast<float>(row * glyph_height);

					const uint32_t index = row_index + col;

					const uint16_t glyph_index = glyph_indices[index];

					const ConsoleColour bg_colour = bg_colours[index];

					if (bg_colour.rgb != prev_bg_colour.rgb)
					{
						bg_brush->SetColor(D2D1_COLOR_F{ static_cast<float>(bg_colour.r) / 255.0F, static_cast<float>(bg_colour.g) / 255.0F, static_cast<float>(bg_colour.b) / 255.0F, 1.0F });

						prev_bg_colour = bg_colour;
					}

					render_target->FillRectangle(D2D1_RECT_F{ x, y, x + static_cast<float>(glyph_width), y + static_cast<float>(glyph_height) }, bg_brush);

					// No need to draw empty characters.
					if (glyph_index == empty_glyph_index)
						continue;

					const ConsoleColour fg_colour = fg_colours[index];

					if (fg_colour.rgb != prev_fg_colour.rgb)
					{
						fg_brush->SetColor(D2D1_COLOR_F{ static_cast<float>(fg_colour.r) / 255.0F, static_cast<float>(fg_colour.g) / 255.0F, static_cast<float>(fg_colour.b) / 255.0F, 1.0F });

						prev_fg_colour = fg_colour;
					}

					glyph_run.glyphIndices = &glyph_index;

					render_target->DrawGlyphRun(D2D1_POINT_2F{ x + 1.0F, y + static_cast<float>(glyph_height - 1) - glyph_descent }, &glyph_run, fg_brush);
				}
			}

			const HRESULT draw_result = render_target->EndDraw();

			if (draw_result == S_OK)
				break;

			if (draw_result != D2DERR_RECREATE_TARGET)
				error(L"Drawing failed (0x%X)", draw_result);
		}

		if (!ValidateRect(hwnd, nullptr))
			error(L"ValidateRect failed");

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
		{
			uint32_t codepoint = info->codepoint;

			if (codepoint == '\t')
				codepoint = ' ';

			if (codepoint < PRELOADED_GLYPH_INDEX_COUNT)
			{
				attach->glyph_indices[index] = attach->ascii_glyph_indices[codepoint];
			}
			else
			{
				const HRESULT hr = attach->font_face->GetGlyphIndices(&codepoint, 1, attach->glyph_indices + index);

				if (hr != S_OK)
					attach->glyph_indices[index] = 0;
			}
		}

		if (info->update_bg_colour)
			attach->bg_colours[index] = info->bg_colour;

		if (info->update_fg_colour)
			attach->fg_colours[index] = info->fg_colour;

		if (info->redraw)
		{
			if (!InvalidateRect(hwnd, nullptr, false))
				error(L"InvalidateRect failed");
		}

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
		else if (wparam == CONSOLE_BUFFER_SIZE_BY_DIPS)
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

		const uint64_t glyph_indices_size = capacity * sizeof(attach->glyph_indices);
		const uint64_t fg_colours_size = capacity * sizeof(attach->fg_colours);
		const uint64_t bg_colours_size = capacity * sizeof(attach->bg_colours);

		char* const allocation = static_cast<char*>(malloc(glyph_indices_size + fg_colours_size + bg_colours_size));

		memset(allocation, 0, glyph_indices_size + fg_colours_size + bg_colours_size);

		uint16_t* const new_glyph_indices = reinterpret_cast<uint16_t*>(allocation);
		ConsoleColour* const new_fg_colours = reinterpret_cast<ConsoleColour*>(allocation + glyph_indices_size);
		ConsoleColour* const new_bg_colours = reinterpret_cast<ConsoleColour*>(allocation + glyph_indices_size + fg_colours_size);

		for (uint64_t i = 0; i != capacity; ++i)
			new_glyph_indices[i] = attach->ascii_glyph_indices[' '];

		const uint32_t preserved_cols = new_cols < attach->cols ? new_cols : attach->cols;
		const uint32_t preserved_rows = new_rows < attach->rows ? new_rows : attach->rows;

		const uint32_t old_cols = attach->cols;

		const uint16_t* const old_glyph_indices = attach->glyph_indices;
		const ConsoleColour* const old_fg_colours = attach->fg_colours;
		const ConsoleColour* const old_bg_colours = attach->bg_colours;

		for (uint32_t row = 0; row != preserved_rows; ++row)
		{
			for (uint32_t col = 0; col != preserved_cols; ++col)
			{
				const uint32_t new_index = col + row * new_cols;
				const uint32_t old_index = col + row * old_cols;

				new_glyph_indices[new_index] = old_glyph_indices[old_index];
				new_fg_colours[new_index] = old_fg_colours[old_index];
				new_bg_colours[new_index] = old_bg_colours[old_index];
			}
		}

		free(attach->glyph_indices);

		attach->cols = new_cols;
		attach->rows = new_rows;
		attach->glyph_indices = new_glyph_indices;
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

	WNDCLASSEXW cls{};
	cls.cbSize = sizeof(cls);
	cls.style = 0;
	cls.lpfnWndProc = &console_window_fn;
	cls.cbClsExtra = 0;
	cls.cbWndExtra = 0;
	cls.hInstance = hinst;
	cls.hIcon = nullptr;
	cls.hCursor = cursor;
	cls.hbrBackground = nullptr;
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
