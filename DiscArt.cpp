#include "DiscArt.h"

#include <math.h>

#include <algorithm>

#include <Bitmap.h>
#include <View.h>


void
PaintDisc(BView* view, BRect r, rgb_color accent, float shown, bool live, float phase)
{
	const int size = (int)(r.Width() + 1);
	if (size < 8)
		return;
	BBitmap bitmap(BRect(0, 0, size - 1, size - 1), B_RGBA32);
	uint8* bits = (uint8*)bitmap.Bits();
	const float radius = size / 2.0f;
	for (int y = 0; y < size; y++) {
		uint32* row = (uint32*)(bits + y * bitmap.BytesPerRow());
		for (int x = 0; x < size; x++) {
			const float dx = x + 0.5f - radius, dy = y + 0.5f - radius;
			const float distance = sqrtf(dx * dx + dy * dy);
			const float edge = std::max(0.0f, std::min(1.0f, radius - distance));
			const float hole = std::max(0.0f, std::min(1.0f, (distance - radius * 0.17f) * 2));
			float alpha = edge * hole;
			if (alpha <= 0) {
				row[x] = 0;
				continue;
			}
			const float unit = distance / radius;
			const float angle = atan2f(dx, -dy);	// 0 at the top, clockwise
			const float turn = (angle < 0 ? angle + 2 * M_PI : angle) / (2 * M_PI);
			float red, green, blue;
			if (unit < 0.34f) {
				// the clear hub ring
				red = green = blue = 225;
				alpha *= 0.55f;
			} else {
				const float sheen = 0.5f + 0.5f * cosf(2 * (angle - phase));
				const float light = (live ? 178 : 168) + 60 * sheen;
				red = light + 14 * cosf(angle * 3 - phase);
				green = light + 14 * cosf(angle * 3 - phase + 2.1f);
				blue = light + 14 * cosf(angle * 3 - phase + 4.2f);
				if (turn <= shown) {
					if (unit > 0.80f) {
						// the solid band at the edge
						red = accent.red;
						green = accent.green;
						blue = accent.blue;
					} else {
						red = red * 0.4f + accent.red * 0.6f;
						green = green * 0.4f + accent.green * 0.6f;
						blue = blue * 0.4f + accent.blue * 0.6f;
					}
				}
				if (shown > 0 && shown < 1 && unit < 0.94f
						&& fabsf(turn - shown) * M_PI * 2 * unit * radius < 0.7f) {
					// the wedge's leading edge
					red = accent.red * 0.6f;
					green = accent.green * 0.6f;
					blue = accent.blue * 0.6f;
				}
			}
			if (unit > 0.94f) {
				// a darker rim keeps the shape on any background
				red *= 0.55f;
				green *= 0.55f;
				blue *= 0.55f;
			}
			red = std::min(255.0f, std::max(0.0f, red));
			green = std::min(255.0f, std::max(0.0f, green));
			blue = std::min(255.0f, std::max(0.0f, blue));
			const uint8 a = (uint8)(alpha * (live ? 255 : 200));
			// premultiplied, BGRA in memory
			row[x] = ((uint32)a << 24) | ((uint32)(red * a / 255) << 16)
				| ((uint32)(green * a / 255) << 8) | (uint32)(blue * a / 255);
		}
	}
	view->SetDrawingMode(B_OP_ALPHA);
	view->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_COMPOSITE);
	view->DrawBitmap(&bitmap, r.LeftTop());
}
