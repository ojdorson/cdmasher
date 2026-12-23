#include "RipMonitor.h"

#include "DiscArt.h"

#include <Archivable.h>
#include <Autolock.h>
#include <Box.h>
#include <Catalog.h>
#include <ColorControl.h>
#include <Deskbar.h>
#include <Dragger.h>
#include <Locker.h>
#include <MenuItem.h>
#include <PopUpMenu.h>
#include <Roster.h>
#include <Volume.h>
#include <VolumeRoster.h>
#include <fs_info.h>
#include <StringView.h>
#include <FindDirectory.h>
#include <Font.h>
#include <Path.h>
#include <ToolTip.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <Screen.h>
#include <View.h>

#include <algorithm>
#include <map>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <string.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "RipMonitor"


static float
MonitorMargin()
{
	return be_plain_font->Size() * 0.8f;
}


namespace {

struct Geometry {
	float		em, line, margin;
	float		blockW, blockH;		// one drive's share
	float		disc;				// a disc's diameter
	float		textW;				// the text beside a disc, in a column
	int32		perRow;
	float		totalsH;
};


Geometry
GeometryFor(MonitorLayout layout, size_t count, bool names)
{
	Geometry g;
	g.em = be_plain_font->Size();
	font_height height;
	be_plain_font->GetHeight(&height);
	g.line = ceilf(height.ascent + height.descent);
	g.margin = MonitorMargin();
	g.textW = names ? g.em * 14 : g.em * 12;
	switch (layout) {
		case MONITOR_BLOCKS:
			g.disc = g.em * 4.3f;
			g.blockW = names ? g.em * 12.5f : g.em * 7.5f;
			g.blockH = g.disc + g.line * (names ? 2.9f : 1.7f);
			g.perRow = names ? 4 : 6;
			g.totalsH = g.line * 2.6f;
			break;
		default:
			g.disc = names ? g.line * 2.9f : g.line * 2.4f;
			g.blockW = g.textW + g.em * 0.6f + g.disc;
			g.blockH = names ? g.line * 3.5f : g.line * 3.0f;
			g.perRow = 1;
			g.totalsH = g.line * 4.8f;
			break;
	}
	if (count > 0 && (int32)count < g.perRow)
		g.perRow = (int32)count;
	return g;
}


BRect
RowRect(const Geometry& g, int32 index)
{
	const float x = g.margin + (index % g.perRow) * g.blockW;
	const float y = g.margin + (index / g.perRow) * g.blockH;
	return BRect(x, y, x + g.blockW - 1, y + g.blockH - 1);
}


int32
RowCount(const Geometry& g, size_t count)
{
	return (int32)((count + g.perRow - 1) / g.perRow);
}

}	// namespace


BSize
MonitorSize(size_t rowCount, MonitorLayout layout, bool names, bool totals)
{
	Geometry g = GeometryFor(layout, rowCount, names);
	const float width = std::max(g.margin * 2 + g.perRow * g.blockW, g.em * 21);
	return BSize(width, g.margin * 2 + std::max<int32>(1, RowCount(g, rowCount)) * g.blockH
		+ (totals ? g.totalsH : 0));
}


int32
MonitorRowAt(size_t rowCount, MonitorLayout layout, bool names, BPoint where)
{
	Geometry g = GeometryFor(layout, rowCount, names);
	for (size_t i = 0; i < rowCount; i++) {
		if (RowRect(g, i).Contains(where))
			return (int32)i;
	}
	return -1;
}


static const char*
MonitorStateText(MonitorState state)
{
	switch (state) {
		case MONITOR_NO_DISC:	return B_TRANSLATE("No disc");
		case MONITOR_READY:		return B_TRANSLATE("Ready");
		case MONITOR_RIPPING:	return B_TRANSLATE("Ripping");
		case MONITOR_QUEUED:	return B_TRANSLATE("Waiting its turn");
		case MONITOR_DONE:		return B_TRANSLATE("Done");
		case MONITOR_PROBLEMS:	return B_TRANSLATE("Done, with problems");
		case MONITOR_TRAY_OPEN:	return B_TRANSLATE("Tray open");
		case MONITOR_STALLED:	return B_TRANSLATE("Not responding");
		case MONITOR_STOPPED:	return B_TRANSLATE("Stopped");
		case MONITOR_RECOVERING:	return B_TRANSLATE("Recovering");
		case MONITOR_APP_CLOSED:	return B_TRANSLATE("No disc mounted");
		case MONITOR_DISC_IN:	return B_TRANSLATE("Disc in drive");
	}
	return "";
}


static bool
Reading(MonitorState state)
{
	return state == MONITOR_RIPPING || state == MONITOR_RECOVERING;
}


// the figures that go with a disc
static BString
MonitorFigures(const MonitorRow& r, float fraction)
{
	BString numbers;
	if (Reading(r.state)) {
		BString part;
		if (r.readX > 0) {
			part.SetToFormat(B_TRANSLATE("Disc %.1f×"), r.readX);
			numbers << part;
		}
		if (r.encodeX > 0) {
			part.SetToFormat(B_TRANSLATE("Encode %.0f×"), r.encodeX);
			numbers << (numbers.IsEmpty() ? "" : "  ·  ") << part;
		}
		if (numbers.IsEmpty()) {
			part.SetToFormat(B_TRANSLATE("%d encoding"), (int)r.encoders);
			numbers << part;
		}
	} else if (r.state == MONITOR_DONE || r.state == MONITOR_PROBLEMS) {
		int32 seconds = r.elapsed / 1000000;
		numbers.SetToFormat("%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
		if (r.total > 0) {
			BString tracks;
			tracks.SetToFormat(B_TRANSLATE("  ·  %d of %d tracks"), (int)r.finished, (int)r.total);
			numbers << tracks;
		}
	} else if (r.state == MONITOR_STALLED)
		numbers = MonitorStateText(r.state);
	return numbers;
}


BString
MonitorRowDetails(const MonitorRow& r)
{
	BString text(r.name);
	if (!r.album.IsEmpty())
		text << " — " << r.album;
	text << "\n" << MonitorStateText(r.state);
	if (r.state == MONITOR_RIPPING || r.state == MONITOR_STALLED) {
		float fraction = std::min(1.0f, std::max(0.0f, r.progress));
		BString part;
		part.SetToFormat("  %d%%", (int)(fraction * 100));
		text << part;
		int32 seconds = r.elapsed / 1000000;
		part.SetToFormat("\n%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
		text << part;
		if (r.state == MONITOR_RIPPING && fraction > 0.02f) {
			int32 remaining = (int32)(seconds * (1 - fraction) / fraction);
			part.SetToFormat(B_TRANSLATE("  ·  about %d:%02d left"), (int)(remaining / 60),
				(int)(remaining % 60));
			text << part;
		}
	}
	if (r.total > 0) {
		BString part;
		part.SetToFormat(B_TRANSLATE("\n%d of %d tracks"), (int)r.finished, (int)r.total);
		text << part;
	}
	return text;
}


void
DrawMonitorRows(BView* v, const std::vector<MonitorRow>& rows, const MonitorLook& look,
	MonitorLayout layout, bool names, bool showTotals)
{
	BRect bounds = v->Bounds();
	const Geometry g = GeometryFor(layout, rows.size(), names);

	if (look.alpha) {
		v->SetDrawingMode(B_OP_ALPHA);
		v->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
	}
	auto text = [&](const BString& string, BPoint at, rgb_color color, const BFont* font) {
		v->SetFont(font);
		if (look.shadow) {
			v->SetHighColor(look.shadowColor);
			v->DrawString(string, BPoint(at.x + 1, at.y + 1));
		}
		v->SetHighColor(color);
		v->DrawString(string, at);
	};
	auto fitted = [&](BString string, const BFont* font, float width) {
		font->TruncateString(&string, B_TRUNCATE_END, width);
		return string;
	};
	auto centered = [&](const BString& string, float centre, float y, rgb_color color,
			const BFont* font) {
		v->SetFont(font);
		text(string, BPoint(centre - v->StringWidth(string) / 2, y), color, font);
	};

	// a disc: the replicant's compact disc, with a wedge that fills clockwise from the top
	auto drawDisc = [&](BPoint centre, float diameter, float fraction, rgb_color fill,
			bool live) {
		const float left = floorf(centre.x - diameter / 2), top = floorf(centre.y - diameter / 2);
		PaintDisc(v, BRect(left, top, left + diameter - 1, top + diameter - 1), fill, fraction,
			live, 0.6f);
		if (look.alpha) {
			v->SetDrawingMode(B_OP_ALPHA);
			v->SetBlendingMode(B_PIXEL_ALPHA, B_ALPHA_OVERLAY);
		} else
			v->SetDrawingMode(B_OP_COPY);
	};

	// a badge in the disc's corner says where it stands
	auto drawMark = [&](BPoint centre, float diameter, MonitorState state) {
		if (state != MONITOR_DONE && state != MONITOR_PROBLEMS && state != MONITOR_STALLED
				&& state != MONITOR_QUEUED && state != MONITOR_TRAY_OPEN
				&& state != MONITOR_STOPPED && state != MONITOR_RECOVERING)
			return;
		const float badge = std::max(10.0f, diameter * 0.5f);
		const BPoint c(centre.x + diameter / 2 - badge / 2 + 2, centre.y + diameter / 2 - badge / 2 + 2);
		rgb_color colour = make_color(110, 110, 120);
		if (state == MONITOR_DONE)
			colour = make_color(70, 160, 70);
		else if (state == MONITOR_PROBLEMS)
			colour = make_color(225, 150, 30);
		else if (state == MONITOR_STALLED)
			colour = make_color(210, 70, 60);
		else if (state == MONITOR_RECOVERING)
			colour = make_color(60, 120, 210);
		v->SetHighColor(colour);
		v->FillEllipse(c, badge / 2, badge / 2);
		v->SetHighColor(tint_color(colour, B_DARKEN_2_TINT));
		v->SetPenSize(1);
		v->StrokeEllipse(c, badge / 2, badge / 2);
		const float s = badge * 0.3f;
		auto line = [&](float x1, float y1, float x2, float y2) {
			v->StrokeLine(BPoint(c.x + x1 * s, c.y + y1 * s), BPoint(c.x + x2 * s, c.y + y2 * s));
		};
		auto stroke = [&](rgb_color color, float pen) {
			v->SetHighColor(color);
			v->SetPenSize(pen);
			v->SetLineMode(B_ROUND_CAP, B_ROUND_JOIN);
			switch (state) {
				case MONITOR_DONE:
					line(-1, 0.1f, -0.3f, 0.8f);
					line(-0.3f, 0.8f, 1, -0.7f);
					break;
				case MONITOR_PROBLEMS:
					line(0, -0.9f, 0, 0.25f);
					line(0, 0.85f, 0, 0.85f);
					break;
				case MONITOR_QUEUED:
					// an hourglass
					line(-0.7f, -0.9f, 0.7f, -0.9f);
					line(0.7f, -0.9f, 0, 0);
					line(0, 0, 0.7f, 0.9f);
					line(0.7f, 0.9f, -0.7f, 0.9f);
					line(-0.7f, 0.9f, 0, 0);
					line(0, 0, -0.7f, -0.9f);
					break;
				case MONITOR_STOPPED:
					// a square
					line(-0.7f, -0.7f, 0.7f, -0.7f);
					line(0.7f, -0.7f, 0.7f, 0.7f);
					line(0.7f, 0.7f, -0.7f, 0.7f);
					line(-0.7f, 0.7f, -0.7f, -0.7f);
					break;
				case MONITOR_RECOVERING:
					// two arrows chasing each other round a circle
					for (int half = 0; half < 2; half++) {
						const float base = half * M_PI;
						for (int k = 0; k < 6; k++) {
							const float t1 = base + 0.35f + k * 0.4f;
							const float t2 = base + 0.35f + (k + 1) * 0.4f;
							line(0.85f * cosf(t1), 0.85f * sinf(t1), 0.85f * cosf(t2),
								0.85f * sinf(t2));
						}
						const float end = base + 0.35f + 6 * 0.4f;
						const float ex = 0.85f * cosf(end), ey = 0.85f * sinf(end);
						line(ex, ey, ex + 0.5f * cosf(end + 2.0f), ey + 0.5f * sinf(end + 2.0f));
						line(ex, ey, ex + 0.5f * cosf(end - 0.15f - 1.2f),
							ey + 0.5f * sinf(end - 0.15f - 1.2f));
					}
					break;
				case MONITOR_TRAY_OPEN:
					// the eject symbol: a triangle over a bar
					line(-0.9f, 0.2f, 0.9f, 0.2f);
					line(0.9f, 0.2f, 0, -0.85f);
					line(0, -0.85f, -0.9f, 0.2f);
					line(-0.9f, 0.85f, 0.9f, 0.85f);
					break;
				default:
					// a question mark: the hook, then the stem and the dot
					for (int k = 0; k < 12; k++) {
						const float t1 = M_PI * (1.1f + k * 0.08f);
						const float t2 = M_PI * (1.1f + (k + 1) * 0.08f);
						line(0.9f * cosf(t1), -0.35f + 0.65f * sinf(t1), 0.9f * cosf(t2),
							-0.35f + 0.65f * sinf(t2));
					}
					line(0.9f * cosf(M_PI * 2.06f), -0.35f + 0.65f * sinf(M_PI * 2.06f), 0, 0.35f);
					line(0, 0.35f, 0, 0.5f);
					line(0, 0.95f, 0, 0.95f);
					break;
			}
		};
		stroke(make_color(255, 255, 255), std::max(1.5f, badge / 7));
		v->SetPenSize(1);
		v->SetLineMode(B_BUTT_CAP, B_MITER_JOIN);
	};

	double totalRead = 0;
	int32 totalEncoders = 0, finished = 0, total = 0, ripping = 0;

	for (size_t i = 0; i < rows.size(); i++) {
		const MonitorRow& r = rows[i];
		const BRect cell = RowRect(g, i);
		float fraction = std::min(1.0f, std::max(0.0f, r.progress));
		rgb_color fill = r.hasColor ? r.color : ui_color(B_STATUS_BAR_COLOR);
		if (r.state == MONITOR_STALLED)
			fill = make_color(210, 70, 60);
		else if (r.state == MONITOR_STOPPED)
			fill = look.dim;
		else if (r.state != MONITOR_RIPPING && r.state != MONITOR_RECOVERING)
			fraction = 0;
		const bool live = r.state != MONITOR_NO_DISC && r.state != MONITOR_APP_CLOSED
			&& r.state != MONITOR_TRAY_OPEN;
		BFont percentFont(be_bold_font);
		percentFont.SetSize(be_bold_font->Size() + 2);

		BString percent;
		if (r.state == MONITOR_RIPPING)
			percent.SetToFormat("%d%%", (int)(fraction * 100));
		const BString figures = MonitorFigures(r, fraction);
		BString quiet(r.album.IsEmpty() ? BString(MonitorStateText(r.state)) : r.album);

		if (layout == MONITOR_COLUMN) {
			const float left = cell.left;
			if (names) {
				text(fitted(r.name, be_bold_font, g.textW), BPoint(left, cell.top + g.line),
					look.text, be_bold_font);
				text(fitted(quiet, be_plain_font, g.textW),
					BPoint(left, cell.top + g.line * 2), look.dim, be_plain_font);
				text(fitted(figures.IsEmpty() && !r.album.IsEmpty()
						? BString(MonitorStateText(r.state)) : figures, be_plain_font, g.textW),
					BPoint(left, cell.top + g.line * 3), look.dim, be_plain_font);
			} else {
				// the state or figures, and how long it has taken
				BString first = Reading(r.state) && !figures.IsEmpty()
					? figures : BString(MonitorStateText(r.state));
				BString second;
				if (Reading(r.state) || r.state == MONITOR_STALLED) {
					int32 seconds = r.elapsed / 1000000;
					second.SetToFormat("%d:%02d", (int)(seconds / 60), (int)(seconds % 60));
					if (r.total > 0) {
						BString tracks;
						tracks.SetToFormat("  ·  %d of %d tracks", (int)r.finished, (int)r.total);
						second << tracks;
					}
				} else if (r.state == MONITOR_DONE || r.state == MONITOR_PROBLEMS)
					second = figures;
				text(fitted(first, be_plain_font, g.textW), BPoint(left, cell.top + g.line * 1.3f),
					look.text, be_plain_font);
				text(fitted(second, be_plain_font, g.textW),
					BPoint(left, cell.top + g.line * 2.4f), look.dim, be_plain_font);
			}
			BPoint centre(left + g.textW + g.em * 0.6f + g.disc / 2, cell.top + g.disc / 2 + 1);
			drawDisc(centre, g.disc, fraction, fill, live);
			if (!percent.IsEmpty())
				centered(percent, centre.x, centre.y + g.line * 0.3f, look.text, &percentFont);
			drawMark(centre, g.disc, r.state);
		} else {
			const float centre = cell.left + g.blockW / 2;
			const float width = g.blockW - g.em * 0.4f;
			BPoint discCentre(centre, cell.top + g.disc / 2 + 1);
			drawDisc(discCentre, g.disc, fraction, fill, live);
			if (!percent.IsEmpty())
				centered(percent, centre, discCentre.y + g.line * 0.3f, look.text, &percentFont);
			drawMark(discCentre, g.disc, r.state);
			float y = cell.top + g.disc + g.line * 1.2f;
			if (names) {
				BString head(r.name);
				if (!r.album.IsEmpty())
					head << ": " << r.album;
				centered(fitted(head, be_bold_font, width), centre, y, look.text, be_bold_font);
				y += g.line * 1.2f;
			}
			BString stats = figures;
			if (!Reading(r.state) && r.state != MONITOR_DONE
					&& r.state != MONITOR_PROBLEMS)
				stats = MonitorStateText(r.state);
			else if (r.state == MONITOR_DONE)
				stats = B_TRANSLATE("Done");
			else if (r.state == MONITOR_PROBLEMS)
				stats = B_TRANSLATE("Done, with problems");
			else if (!names && r.readX > 0)
				stats.SetToFormat("%.1f×", r.readX);
			centered(fitted(stats, be_plain_font, width), centre, y, look.dim, be_plain_font);
		}

		if (r.state == MONITOR_RIPPING || r.state == MONITOR_STALLED
				|| r.state == MONITOR_RECOVERING) {
			totalRead += r.readX;
			totalEncoders += r.encoders;
			ripping++;
		}
		finished += r.finished;
		total += r.total;
	}

	if (!showTotals)
		return;

	// the totals, as live figures
	const float top = g.margin + std::max<int32>(1, RowCount(g, rows.size())) * g.blockH;
	v->SetHighColor(look.border);
	v->StrokeLine(BPoint(g.margin, top), BPoint(bounds.right - g.margin, top));
	const float room = bounds.Width() - g.margin * 2;
	text(B_TRANSLATE("All drives"), BPoint(g.margin, top + g.line * 1.2f), look.text,
		be_bold_font);
	BString count;
	count.SetToFormat(B_TRANSLATE("%d ripping"), (int)ripping);
	double mib = totalRead * 44100 * 4 / (1024 * 1024);
	BString together;
	together.SetToFormat(B_TRANSLATE("Disc %.1f× together"), totalRead);
	BString rate;
	rate.SetToFormat(B_TRANSLATE("%.1f MiB/s  ·  %d encoding"), mib, (int)totalEncoders);
	BString tracks;
	tracks.SetToFormat(B_TRANSLATE("%d of %d tracks done"), (int)finished, (int)total);
	if (layout == MONITOR_COLUMN) {
		// short lines, so none is cut off in the narrow column
		text(fitted(count << "  ·  " << together, be_plain_font, room),
			BPoint(g.margin, top + g.line * 2.3f), look.dim, be_plain_font);
		text(fitted(rate, be_plain_font, room), BPoint(g.margin, top + g.line * 3.3f), look.dim,
			be_plain_font);
		text(fitted(tracks, be_plain_font, room), BPoint(g.margin, top + g.line * 4.3f), look.dim,
			be_plain_font);
	} else {
		count << "  ·  " << together << "  ·  " << rate << "  ·  " << tracks;
		text(fitted(count, be_plain_font, room), BPoint(g.margin, top + g.line * 2.3f), look.dim,
			be_plain_font);
	}
}


static MonitorLook
PanelLook()
{
	MonitorLook look;
	look.text = ui_color(B_PANEL_TEXT_COLOR);
	look.dim = tint_color(look.text, B_DISABLED_LABEL_TINT);
	look.track = tint_color(ui_color(B_PANEL_BACKGROUND_COLOR), B_DARKEN_1_TINT);
	look.border = ui_color(B_PANEL_TEXT_COLOR);
	return look;
}


// ---- the desktop widget

static const char* const kSignature = "application/x-vnd.OJDorson-CDMasher";
static const char* const kWidgetName = "CDMasherMonitor";

static BLocker sWidgetLock("monitor widgets");
static std::vector<BMessenger> sWidgets;


void
MonitorWidgetRegister(const BMessenger& widget)
{
	BAutolock lock(sWidgetLock);
	for (const BMessenger& known : sWidgets) {
		if (known == widget)
			return;
	}
	sWidgets.push_back(widget);
}


bool
MonitorWidgetsExist()
{
	BAutolock lock(sWidgetLock);
	return !sWidgets.empty();
}


static BString
DrivesSeenFile()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	path.Append("CDMasher/drives-seen");
	return BString(path.Path());
}


// The drives as of the last run, so a widget can show them before CD Masher has started.
static void
SaveDrivesSeen(const std::vector<MonitorRow>& rows)
{
	BString text;
	for (const MonitorRow& r : rows) {
		if (r.device.IsEmpty())
			continue;
		text << r.device << "\t" << r.name << "\t" << (r.hasColor ? 1 : 0) << "\t"
			<< (int32)((r.color.red << 16) | (r.color.green << 8) | r.color.blue) << "\n";
	}
	static BString sLast;
	if (text == sLast)
		return;
	sLast = text;
	if (FILE* file = fopen(DrivesSeenFile().String(), "w")) {
		fputs(text.String(), file);
		fclose(file);
	}
}


static std::vector<MonitorRow>
LoadDrivesSeen()
{
	std::vector<MonitorRow> rows;
	if (FILE* file = fopen(DrivesSeenFile().String(), "r")) {
		char line[1024];
		while (fgets(line, sizeof(line), file) != NULL) {
			BString text(line);
			text.RemoveAll("\n");
			int32 first = text.FindFirst('\t');
			if (first < 0)
				continue;
			MonitorRow row;
			text.CopyInto(row.device, 0, first);
			BString rest;
			text.CopyInto(rest, first + 1, text.Length() - first - 1);
			int32 second = rest.FindFirst('\t');
			if (second < 0)
				continue;
			rest.CopyInto(row.name, 0, second);
			int colored = 0, packed = 0;
			sscanf(rest.String() + second + 1, "%d\t%d", &colored, &packed);
			row.hasColor = colored != 0;
			row.color = make_color((packed >> 16) & 255, (packed >> 8) & 255, packed & 255);
			row.state = MONITOR_APP_CLOSED;
			rows.push_back(row);
		}
		fclose(file);
	}
	return rows;
}


void
MonitorWidgetPush(const std::vector<MonitorRow>& rows)
{
	SaveDrivesSeen(rows);
	BMessage message(kMsgMonitorWidgetRows);
	for (const MonitorRow& r : rows) {
		BMessage one;
		one.AddString("device", r.device);
		one.AddString("name", r.name);
		one.AddString("album", r.album);
		one.AddInt32("state", r.state);
		one.AddFloat("progress", r.progress);
		one.AddDouble("read", r.readX);
		one.AddDouble("encode", r.encodeX);
		one.AddInt32("encoders", r.encoders);
		one.AddBool("has color", r.hasColor);
		one.AddInt32("color", (r.color.red << 16) | (r.color.green << 8) | r.color.blue);
		one.AddInt64("elapsed", r.elapsed);
		one.AddInt32("finished", r.finished);
		one.AddInt32("total", r.total);
		message.AddMessage("row", &one);
	}
	BAutolock lock(sWidgetLock);
	for (size_t i = 0; i < sWidgets.size();) {
		if (sWidgets[i].SendMessage(&message, (BHandler*)NULL, 200000) != B_OK)
			sWidgets.erase(sWidgets.begin() + i);
		else
			i++;
	}
}


enum { WIDGET_LIGHT = 0, WIDGET_DARK, WIDGET_PANEL };


// a menu entry with a square of its colour before the name
class SwatchItem : public BMenuItem {
public:
	SwatchItem(const char* label, rgb_color color, BMessage* message)
		:
		BMenuItem(label, message),
		fColor(color)
	{
	}

	virtual void GetContentSize(float* width, float* height)
	{
		BMenuItem::GetContentSize(width, height);
		*width += Swatch() + be_plain_font->Size() * 0.6f;
	}

	virtual void DrawContent()
	{
		BMenu* menu = Menu();
		const BPoint at = ContentLocation();
		const float size = Swatch();
		BRect square(at.x, at.y + 1, at.x + size, at.y + 1 + size);
		menu->SetHighColor(fColor);
		menu->FillRect(square);
		menu->SetHighColor(0, 0, 0, 160);
		menu->StrokeRect(square);
		menu->MovePenTo(at.x + size + be_plain_font->Size() * 0.6f, menu->PenLocation().y);
		BMenuItem::DrawContent();
	}

private:
	static float Swatch() { return be_plain_font->Size() * 0.9f; }

	rgb_color	fColor;
};


// the colour chooser Haiku gives every app, for a colour that isn't in the list
class ColorWindow : public BWindow {
public:
	ColorWindow(const BString& device, const BString& drive, rgb_color current)
		:
		BWindow(BRect(120, 120, 400, 300), "Disc colour", B_FLOATING_WINDOW_LOOK,
			B_NORMAL_WINDOW_FEEL, B_NOT_ZOOMABLE | B_AUTO_UPDATE_SIZE_LIMITS
				| B_ASYNCHRONOUS_CONTROLS | B_CLOSE_ON_ESCAPE),
		fDevice(device)
	{
		SetTitle(BString("Disc colour: ") << drive);
		BMessage* change = new BMessage('clCh');
		fControl = new BColorControl(BPoint(8, 8), B_CELLS_32x8, 6, "colour", change);
		fControl->SetValue(current);
		fControl->SetTarget(this);
		BLayoutBuilder::Group<>(this, B_VERTICAL, 0)
			.SetInsets(B_USE_SMALL_INSETS)
			.Add(fControl);
	}

	virtual void MessageReceived(BMessage* message)
	{
		if (message->what == 'clCh') {
			const rgb_color color = fControl->ValueAsColor();
			BMessage set(kMsgMonitorSetColor);
			set.AddString("device", fDevice);
			set.AddInt32("color", (color.red << 16) | (color.green << 8) | color.blue);
			BMessenger(kSignature).SendMessage(&set);
			return;
		}
		BWindow::MessageReceived(message);
	}

private:
	BString			fDevice;
	BColorControl*	fControl;
};


struct PaletteEntry {
	const char*	name;
	rgb_color	color;
};

static const PaletteEntry kPalette[] = {
	{ "Blue", { 51, 102, 152, 255 } },
	{ "Navy", { 30, 50, 110, 255 } },
	{ "Cyan", { 60, 170, 220, 255 } },
	{ "Teal", { 0, 142, 151, 255 } },
	{ "Indigo", { 90, 80, 170, 255 } },
	{ "Purple", { 140, 90, 180, 255 } },
	{ "Magenta", { 190, 60, 150, 255 } },
	{ "Pink", { 225, 120, 160, 255 } },
	{ "Orange", { 255, 105, 20, 255 } },
	{ "Brown", { 140, 100, 60, 255 } },
	{ "Slate", { 110, 125, 140, 255 } },
	{ "Graphite", { 75, 75, 80, 255 } },
};


// the monitor window remembers its layout; each desktop widget remembers its own
static BString
LayoutFile()
{
	BPath path;
	find_directory(B_USER_SETTINGS_DIRECTORY, &path);
	path.Append("CDMasher/monitor-layout");
	return BString(path.Path());
}


static void
LoadWindowLayout(int32& layout, bool& names)
{
	layout = MONITOR_COLUMN;
	names = true;
	if (FILE* file = fopen(LayoutFile().String(), "r")) {
		int a = MONITOR_COLUMN, b = 1;
		if (fscanf(file, "%d %d", &a, &b) >= 1 && a >= 0 && a < MONITOR_LAYOUT_COUNT) {
			layout = a;
			names = b != 0;
		}
		fclose(file);
	}
}


static void
SaveWindowLayout(int32 layout, bool names)
{
	if (FILE* file = fopen(LayoutFile().String(), "w")) {
		fprintf(file, "%d %d\n", (int)layout, names ? 1 : 0);
		fclose(file);
	}
}


class _EXPORT MonitorWidget : public BView {
public:
	// in the monitor window it is drawn on the panel; its handle drags a copy out to the desktop
	MonitorWidget(BRect frame, const BMessenger* windowTarget = NULL,
			const BString& device = BString())
		:
		BView(frame, kWidgetName, B_FOLLOW_NONE, B_WILL_DRAW | B_PULSE_NEEDED),
		fWindowed(windowTarget != NULL),
		fDevice(device)
	{
		if (windowTarget != NULL) {
			fTarget = *windowTarget;
			fStyle = WIDGET_PANEL;
			LoadWindowLayout(fLayout, fNames);
		}
		SetViewColor(B_TRANSPARENT_COLOR);
		BRect handle(0, 0, 6, 6);
		handle.OffsetTo(frame.Width() - 7, frame.Height() - 7);
		AddChild(new BDragger(handle, this, B_FOLLOW_RIGHT | B_FOLLOW_BOTTOM));
	}

	MonitorWidget(BMessage* archive)
		:
		BView(archive),
		fStyle(archive->GetInt32("style", WIDGET_LIGHT)),
		fLayout(archive->GetInt32("layout", MONITOR_COLUMN)),
		fNames(archive->GetBool("names", true)),
		fDevice(archive->GetString("device", ""))
	{
		// an earlier build had "discs only" as a third layout
		if (fLayout >= MONITOR_LAYOUT_COUNT) {
			fLayout = MONITOR_BLOCKS;
			fNames = false;
		}
		SetViewColor(B_TRANSPARENT_COLOR);
	}

	static BArchivable* Instantiate(BMessage* archive);

	virtual status_t Archive(BMessage* archive, bool deep = true) const
	{
		status_t status = BView::Archive(archive, deep);
		if (status == B_OK)
			status = archive->AddString("add_on", kSignature);
		if (status == B_OK)
			status = archive->AddInt32("style", fWindowed ? (int32)WIDGET_LIGHT : fStyle);
		if (status == B_OK)
			status = archive->AddInt32("layout", fLayout);
		if (status == B_OK)
			status = archive->AddBool("names", fNames);
		if (status == B_OK)
			status = archive->AddString("device", fDevice);
		return status;
	}

	virtual void AttachedToWindow()
	{
		BView::AttachedToWindow();
		if (!fWindowed)
			_Register();
	}

	void SetRows(const std::vector<MonitorRow>& rows)
	{
		if (fDevice.IsEmpty())
			fRows = rows;
		else {
			// a widget for one drive keeps only that drive's row
			std::vector<MonitorRow> mine;
			for (const MonitorRow& row : rows) {
				if (row.device == fDevice)
					mine.push_back(row);
			}
			fRows = mine;
		}
		// the widget is as tall as its rows
		BSize size = MonitorSize(fRows.size(), (MonitorLayout)fLayout, fNames,
		fDevice.IsEmpty() && fRows.size() > 1);
		if (fabsf(size.height - (Bounds().Height() + 1)) > 1) {
			ResizeTo(size.width - 1, size.height - 1);
			if (fWindowed && fDevice.IsEmpty() && Window() != NULL)
				Window()->ResizeTo(size.width - 1, size.height - 1);
		}
		Invalidate();
	}

	virtual void Pulse()
	{
		if (system_time() - fHeard <= 4000000)
			return;
		if (!BMessenger(kSignature).IsValid()) {
			// CD Masher isn't running: what Haiku has mounted is all that is known of the drives
			if (fRows.empty())
				SetRows(LoadDrivesSeen());
			std::map<std::string, std::string> mounted;
			BVolumeRoster roster;
			BVolume volume;
			while (roster.GetNextVolume(&volume) == B_OK) {
				fs_info info;
				if (fs_stat_dev(volume.Device(), &info) == B_OK
						&& strcmp(info.fsh_name, "cdda") == 0)
					mounted[info.device_name] = info.volume_name;
			}
			bool changed = false;
			for (MonitorRow& row : fRows) {
				const auto found = mounted.find(row.device.String());
				const MonitorState state = found != mounted.end() ? MONITOR_DISC_IN
					: MONITOR_APP_CLOSED;
				const BString album = found != mounted.end() ? found->second.c_str() : "";
				if (row.state != state || row.album != album) {
					row.state = state;
					row.album = album;
					row.progress = 0;
					changed = true;
				}
			}
			if (changed)
				SetRows(fRows);
		} else {
			// the app may have been started (or restarted) since
			_Register();
		}
	}

	virtual void Draw(BRect updateRect)
	{
		MonitorLook look;
		if (fStyle == WIDGET_PANEL) {
			SetHighUIColor(B_PANEL_BACKGROUND_COLOR);
			FillRect(Bounds());
			look = PanelLook();
		} else {
			look.alpha = true;
			look.shadow = true;
			if (fStyle == WIDGET_LIGHT) {
				look.text = make_color(255, 255, 255);
				look.dim = make_color(225, 225, 225);
				look.shadowColor = make_color(0, 0, 0, 160);
				look.track = make_color(0, 0, 0, 90);
				look.border = make_color(255, 255, 255, 200);
			} else {
				look.text = make_color(0, 0, 0);
				look.dim = make_color(45, 45, 45);
				look.shadowColor = make_color(255, 255, 255, 160);
				look.track = make_color(255, 255, 255, 90);
				look.border = make_color(0, 0, 0, 200);
			}
		}
		DrawMonitorRows(this, fRows, look, (MonitorLayout)fLayout, fNames,
		fDevice.IsEmpty() && fRows.size() > 1);
	}

	virtual bool GetToolTipAt(BPoint where, BToolTip** tip)
	{
		int32 index = MonitorRowAt(fRows.size(), (MonitorLayout)fLayout, fNames, where);
		if (index < 0)
			return false;
		if (fTip == NULL)
			fTip = new BTextToolTip("");
		fTip->SetText(MonitorRowDetails(fRows[index]).String());
		*tip = fTip;
		return true;
	}

	~MonitorWidget()
	{
		if (fTip != NULL)
			fTip->ReleaseReference();
	}

	virtual void MouseDown(BPoint where)
	{
		uint32 buttons = 0;
		Window()->CurrentMessage()->FindInt32("buttons", (int32*)&buttons);
		if ((buttons & B_SECONDARY_MOUSE_BUTTON) == 0) {
			if (fWindowed) {
				// in the window a click picks that drive's tab
				int32 index = MonitorRowAt(fRows.size(), (MonitorLayout)fLayout, fNames, where);
				if (index >= 0) {
					BMessage pick(kMsgMonitorPick);
					pick.AddString("device", fRows[index].device);
					fTarget.SendMessage(&pick);
				}
			} else {
				// on the desktop a click takes you to that drive's tab, or just to the app
				int32 index = MonitorRowAt(fRows.size(), (MonitorLayout)fLayout, fNames, where);
				if (index >= 0)
					_Pick(fRows[index].device);
				else
					_Action("show");
			}
			return;
		}
		BPopUpMenu* menu = new BPopUpMenu("monitor", false, false);
		menu->SetAsyncAutoDestruct(true);
		// a disc under the pointer can be given its own colour
		const int32 under = MonitorRowAt(fRows.size(), (MonitorLayout)fLayout, fNames, where);
		if (under >= 0) {
			const MonitorRow& row = fRows[under];
			BMenu* colours = new BMenu("Colour of this drive's disc");
			for (const PaletteEntry& entry : kPalette) {
				BMessage* pick = new BMessage(kMsgMonitorSetColor);
				pick->AddString("device", row.device);
				pick->AddInt32("color", (entry.color.red << 16) | (entry.color.green << 8)
					| entry.color.blue);
				BMenuItem* item = new SwatchItem(entry.name, entry.color, pick);
				item->SetTarget(BMessenger(kSignature));
				item->SetMarked(row.hasColor && row.color.red == entry.color.red
					&& row.color.green == entry.color.green
					&& row.color.blue == entry.color.blue);
				colours->AddItem(item);
			}
			colours->AddSeparatorItem();
			BMessage* other = new BMessage(kMsgMonitorWidgetAction);
			other->AddString("action", "other");
			other->AddString("device", row.device);
			other->AddString("name", row.name);
			other->AddInt32("color", (row.color.red << 16) | (row.color.green << 8) | row.color.blue);
			BMenuItem* more = new BMenuItem("Other\xe2\x80\xa6", other);
			more->SetTarget(this);
			colours->AddItem(more);
			BMessage* reset = new BMessage(kMsgMonitorSetColor);
			reset->AddString("device", row.device);
			BMenuItem* none = new BMenuItem("Default colour", reset);
			none->SetTarget(BMessenger(kSignature));
			none->SetMarked(!row.hasColor);
			colours->AddItem(none);
			menu->AddItem(colours);
			menu->AddSeparatorItem();
		}
		auto add = [&](const char* label, const char* action) {
			BMessage* message = new BMessage(kMsgMonitorWidgetAction);
			message->AddString("action", action);
			BMenuItem* item = new BMenuItem(label, message);
			item->SetTarget(this);
			menu->AddItem(item);
			return item;
		};
		if (!fWindowed) {
			add("Show CD Masher", "show");
			menu->AddSeparatorItem();
		}
		add("Column", "layout0")->SetMarked(fLayout == MONITOR_COLUMN);
		add("Blocks", "layout1")->SetMarked(fLayout == MONITOR_BLOCKS);
		menu->AddSeparatorItem();
		add("Drive and album names", "names")->SetMarked(fNames);
		if (!fWindowed) {
			menu->AddSeparatorItem();
			add("Light text", "style0")->SetMarked(fStyle == WIDGET_LIGHT);
			add("Dark text", "style1")->SetMarked(fStyle == WIDGET_DARK);
			add("Panel background", "style2")->SetMarked(fStyle == WIDGET_PANEL);
			menu->AddSeparatorItem();
			add("Show or hide drag handle", "handle");
			add("Remove from the desktop", "remove");
		}
		menu->Go(ConvertToScreen(where), true, false, true);
	}

	virtual void MessageReceived(BMessage* message)
	{
		switch (message->what) {
			case kMsgMonitorWidgetRows:
			{
				fHeard = system_time();
				fRows.clear();
				BMessage one;
				for (int32 i = 0; message->FindMessage("row", i, &one) == B_OK; i++) {
					MonitorRow row;
					row.device = one.GetString("device", "");
					row.name = one.GetString("name", "");
					row.album = one.GetString("album", "");
					row.state = (MonitorState)one.GetInt32("state", MONITOR_NO_DISC);
					row.progress = one.GetFloat("progress", 0);
					row.readX = one.GetDouble("read", 0);
					row.encodeX = one.GetDouble("encode", 0);
					row.encoders = one.GetInt32("encoders", 0);
					row.hasColor = one.GetBool("has color", false);
					const int32 packed = one.GetInt32("color", 0);
					row.color = make_color((packed >> 16) & 255, (packed >> 8) & 255, packed & 255);
					row.elapsed = one.GetInt64("elapsed", 0);
					row.finished = one.GetInt32("finished", 0);
					row.total = one.GetInt32("total", 0);
					fRows.push_back(row);
				}
				SetRows(fRows);
				break;
			}
			case kMsgMonitorWidgetAction:
			{
				const BString action = message->GetString("action", "");
				if (action.StartsWith("style")) {
					fStyle = atoi(action.String() + 5);
					Invalidate();
				} else if (action.StartsWith("layout")) {
					fLayout = std::min<int32>(MONITOR_LAYOUT_COUNT - 1,
						std::max<int32>(0, atoi(action.String() + 6)));
					if (fWindowed)
						SaveWindowLayout(fLayout, fNames);
					SetRows(fRows);
				} else if (action == "other") {
					const int32 packed = message->GetInt32("color", 0);
					(new ColorWindow(message->GetString("device", ""),
						message->GetString("name", ""),
						make_color((packed >> 16) & 255, (packed >> 8) & 255, packed & 255)))->Show();
				} else if (action == "names") {
					fNames = !fNames;
					if (fWindowed)
						SaveWindowLayout(fLayout, fNames);
					SetRows(fRows);
				} else if (action == "handle") {
					fHandles = !fHandles;
					if (fHandles)
						BDragger::ShowAllDraggers();
					else
						BDragger::HideAllDraggers();
				} else if (action == "remove") {
					BMessage remove(B_DELETE_PROPERTY);
					remove.AddSpecifier("Replicant", Name());
					remove.AddSpecifier("Shelf");
					remove.AddSpecifier("View", "PoseView");
					remove.AddSpecifier("Window", "Desktop");
					BMessenger("application/x-vnd.Be-TRAK").SendMessage(&remove,
						(BHandler*)NULL, 1000000);
				} else
					_Action(action.String());
				break;
			}
			default:
				BView::MessageReceived(message);
		}
	}

private:
	void _Register()
	{
		BMessenger app(kSignature);
		if (!app.IsValid())
			return;
		BMessage message(kMsgMonitorWidgetRegister);
		app.SendMessage(&message, BMessenger(this), 200000);
		fHeard = system_time();
	}

	// brings CD Masher forward at the tab of a drive, starting it first if it isn't running
	void _Pick(const BString& device)
	{
		BMessenger app(kSignature);
		if (!app.IsValid()) {
			const char* arguments[] = { "--show-drive", device.String() };
			be_roster->Launch(kSignature, 2, arguments);
			return;
		}
		BMessage pick(kMsgMonitorPick);
		pick.AddString("device", device);
		app.SendMessage(&pick);
		be_roster->ActivateApp(app.Team());
	}

	void _Action(const char* action)
	{
		BMessenger app(kSignature);
		if (!app.IsValid()) {
			if (strcmp(action, "show") == 0)
				be_roster->Launch(kSignature);
			return;
		}
		if (strcmp(action, "show") == 0)
			be_roster->ActivateApp(app.Team());
	}

	BTextToolTip*			fTip = NULL;
	bool					fHandles = false;
	bool					fWindowed = false;
	BMessenger				fTarget;
	int32					fStyle = WIDGET_LIGHT;
	int32					fLayout = MONITOR_COLUMN;
	bool					fNames = true;
	BString					fDevice;				// empty for every drive
	bigtime_t				fHeard = 0;
	std::vector<MonitorRow>	fRows;
};


// not inline: Tracker looks this symbol up in the app's image
BArchivable*
MonitorWidget::Instantiate(BMessage* archive)
{
	if (!validate_instantiation(archive, "MonitorWidget"))
		return NULL;
	return new MonitorWidget(archive);
}


RipMonitor::RipMonitor(const BMessenger& target)
	:
	BWindow(BRect(80, 80, 200, 200), B_TRANSLATE("Rip monitor"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fWidget(NULL)
{
	int32 layout;
	bool names;
	LoadWindowLayout(layout, names);
	BSize size = MonitorSize(1, (MonitorLayout)layout, names);
	BView* back = new BView(Bounds(), "back", B_FOLLOW_ALL, B_WILL_DRAW);
	back->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(back);
	fWidget = new MonitorWidget(BRect(0, 0, size.width - 1, size.height - 1), &target);
	back->AddChild(fWidget);
	ResizeTo(size.width - 1, size.height - 1);
	CenterOnScreen();
	// its thread runs from the start, so rows can be set at any time
	Hide();
	Show();
}


void
RipMonitor::SetRows(const std::vector<MonitorRow>& rows)
{
	if (Lock()) {
		fWidget->SetRows(rows);
		Unlock();
	}
}


bool
RipMonitor::QuitRequested()
{
	if (fDismissed)
		return true;
	Hide();
	return false;
}


void
RipMonitor::Dismiss()
{
	fDismissed = true;
	if (Lock())
		Quit();
}


DriveWidgetsWindow::DriveWidgetsWindow(const BMessenger& target,
	const std::vector<MonitorRow>& rows)
	:
	BWindow(BRect(80, 80, 200, 200), B_TRANSLATE("Desktop drive replicants"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_RESIZABLE | B_ASYNCHRONOUS_CONTROLS),
	fTarget(target)
{
	fBack = new BView(Bounds(), "back", B_FOLLOW_ALL, B_WILL_DRAW);
	fBack->SetViewColor(ui_color(B_PANEL_BACKGROUND_COLOR));
	AddChild(fBack);
	_Build(rows);
	CenterOnScreen();
	Hide();
	Show();
}


// One widget for each drive, one above another, and a line saying what the handles are for.
void
DriveWidgetsWindow::_Build(const std::vector<MonitorRow>& rows)
{
	for (MonitorWidget* widget : fWidgets) {
		widget->RemoveSelf();
		delete widget;
	}
	fWidgets.clear();
	fDevices.clear();
	for (BView* note : fNotes) {
		note->RemoveSelf();
		delete note;
	}
	fNotes.clear();
	int32 layout;
	bool names;
	LoadWindowLayout(layout, names);
	const BSize size = MonitorSize(1, (MonitorLayout)layout, names, false);
	const float gap = 8;
	float y = gap;
	// what the handles are for, then a line, and below it a widget for each drive
	const float line = ceilf(be_plain_font->Size() * 1.3f);
	for (const char* text : { B_TRANSLATE("Drag a drive's lower-right handle"),
			B_TRANSLATE("onto the desktop to keep it there.") }) {
		BStringView* note = new BStringView(BRect(gap, y, gap + size.width - 1, y + line - 1),
			"note", text);
		note->SetTruncation(B_TRUNCATE_END);
		fBack->AddChild(note);
		fNotes.push_back(note);
		y += line;
	}
	y += gap / 2;
	BBox* rule = new BBox(BRect(gap, y, gap + size.width - 1, y + 1), "rule", B_FOLLOW_NONE,
		B_WILL_DRAW, B_FANCY_BORDER);
	fBack->AddChild(rule);
	fNotes.push_back(rule);
	y += 2 + gap;
	for (const MonitorRow& row : rows) {
		if (row.device.IsEmpty())
			continue;
		MonitorWidget* widget = new MonitorWidget(
			BRect(gap, y, gap + size.width - 1, y + size.height - 1), &fTarget, row.device);
		fBack->AddChild(widget);
		widget->SetRows(rows);
		fWidgets.push_back(widget);
		fDevices.push_back(row.device);
		y += size.height + gap;
	}
	ResizeTo(size.width + gap * 2 - 1, y);
}


void
DriveWidgetsWindow::SetRows(const std::vector<MonitorRow>& rows)
{
	if (!Lock())
		return;
	std::vector<BString> devices;
	for (const MonitorRow& row : rows) {
		if (!row.device.IsEmpty())
			devices.push_back(row.device);
	}
	if (devices != fDevices)
		_Build(rows);
	else {
		for (MonitorWidget* widget : fWidgets)
			widget->SetRows(rows);
	}
	Unlock();
}


bool
DriveWidgetsWindow::QuitRequested()
{
	if (fDismissed)
		return true;
	Hide();
	return false;
}


void
DriveWidgetsWindow::Dismiss()
{
	fDismissed = true;
	if (Lock())
		Quit();
}
