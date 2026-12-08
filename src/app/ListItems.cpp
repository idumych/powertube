// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#include "ListItems.h"

#include "Thumbnails.h"

#include <Catalog.h>
#include <ControlLook.h>
#include <Font.h>
#include <View.h>

#include <cstdio>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "Lists"

static const float kPad = 6;


static float
ThumbWidth(float scale)
{
	return ThumbnailCache::kWidth * scale;
}


static float
ItemHeight(const BFont* font)
{
	font_height fh;
	font->GetHeight(&fh);
	float line = ceilf(fh.ascent + fh.descent + fh.leading);
	return std::max<float>(ThumbnailCache::kHeight, line * 3 + kPad) + kPad * 2;
}


static void
DrawBackground(BView* owner, BRect frame, bool selected)
{
	rgb_color background = selected ? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR)
		: ui_color(B_LIST_BACKGROUND_COLOR);
	owner->SetHighColor(background);
	owner->SetLowColor(background);
	owner->FillRect(frame);
	// a hairline between rows
	owner->SetHighColor(tint_color(ui_color(B_LIST_BACKGROUND_COLOR), B_DARKEN_1_TINT));
	owner->StrokeLine(frame.LeftBottom(), frame.RightBottom());
}


// The picture, or a grey box until it's here; the duration on it, bottom right
static void
DrawThumbnail(BView* owner, BRect frame, const BBitmap* bitmap, const std::string& badge)
{
	BRect box(frame.left + kPad, frame.top + kPad, frame.left + kPad + ThumbnailCache::kWidth - 1,
		frame.top + kPad + ThumbnailCache::kHeight - 1);
	if (bitmap != NULL) {
		owner->SetDrawingMode(B_OP_COPY);
		owner->DrawBitmap(bitmap, box);
	} else {
		owner->SetHighColor(tint_color(ui_color(B_LIST_BACKGROUND_COLOR), B_DARKEN_2_TINT));
		owner->FillRect(box);
	}
	if (badge.empty())
		return;
	BFont font(be_plain_font);
	font.SetSize(std::max(9.0f, font.Size() * 0.8f));
	owner->SetFont(&font);
	font_height fh;
	font.GetHeight(&fh);
	float w = font.StringWidth(badge.c_str()) + 6;
	float h = ceilf(fh.ascent + fh.descent) + 2;
	BRect label(box.right - w - 3, box.bottom - h - 3, box.right - 3, box.bottom - 3);
	owner->SetHighColor(0, 0, 0, 200);
	owner->SetDrawingMode(B_OP_ALPHA);
	owner->FillRoundRect(label, 3, 3);
	owner->SetDrawingMode(B_OP_OVER);
	owner->SetHighColor(255, 255, 255);
	owner->DrawString(badge.c_str(), BPoint(label.left + 3, label.bottom - 1 - fh.descent));
	owner->SetDrawingMode(B_OP_COPY);
}


// Text lines right of the picture; the first bold. Returns the next baseline.
static float
DrawLine(BView* owner, BRect frame, float y, const std::string& text, bool bold,
	bool selected, bool dim = false)
{
	BFont font(bold ? be_bold_font : be_plain_font);
	owner->SetFont(&font);
	font_height fh;
	font.GetHeight(&fh);
	float left = frame.left + kPad * 2 + ThumbWidth(1);
	float width = frame.right - kPad - left;
	BString line(text.c_str());
	font.TruncateString(&line, B_TRUNCATE_END, width);
	rgb_color color = selected ? ui_color(B_LIST_SELECTED_ITEM_TEXT_COLOR)
		: ui_color(B_LIST_ITEM_TEXT_COLOR);
	if (dim)
		color = tint_color(color, color.Brightness() > 127 ? B_DARKEN_2_TINT : B_LIGHTEN_1_TINT);
	owner->SetHighColor(color);
	y += ceilf(fh.ascent);
	owner->DrawString(line.String(), BPoint(left, y));
	return y + ceilf(fh.descent + fh.leading) + 2;
}


ResultItem::ResultItem(const MediaInfo& info, ThumbnailCache* thumbnails)
	:
	fInfo(info),
	fThumbnails(thumbnails)
{
}


void
ResultItem::Update(BView* owner, const BFont* font)
{
	BListItem::Update(owner, font);
	SetHeight(ItemHeight(font));
}


void
ResultItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	DrawBackground(owner, frame, IsSelected());
	DrawThumbnail(owner, frame, fThumbnails->Get(fInfo.thumbnail),
		fInfo.isLive ? std::string(B_TRANSLATE("Live")) : DurationString(fInfo.duration));
	float y = frame.top + kPad;
	y = DrawLine(owner, frame, y, fInfo.title.empty() ? fInfo.url : fInfo.title, true,
		IsSelected());
	y = DrawLine(owner, frame, y, fInfo.uploader, false, IsSelected());
	std::string details = DateString(fInfo.uploadDate);
	if (!fInfo.formats.empty()) {
		char count[64];
		snprintf(count, sizeof(count), B_TRANSLATE("%zu formats"), fInfo.formats.size());
		details += details.empty() ? count : std::string("  ") + count;
	}
	if (details.empty())
		details = fInfo.extractor;
	DrawLine(owner, frame, y, details, false, IsSelected(), true);
}


DownloadItem::DownloadItem(int id, const std::vector<Download>* downloads,
	ThumbnailCache* thumbnails)
	:
	fId(id),
	fDownloads(downloads),
	fThumbnails(thumbnails)
{
}


const Download*
DownloadItem::_Download() const
{
	for (const Download& d : *fDownloads)
		if (d.id == fId)
			return &d;
	return NULL;
}


void
DownloadItem::Update(BView* owner, const BFont* font)
{
	BListItem::Update(owner, font);
	SetHeight(ItemHeight(font));
}


std::string
DownloadStatusLine(const Download& d)
{
	std::string line;
	auto add = [&line](const std::string& part) {
		if (part.empty())
			return;
		if (!line.empty())
			line += "  ";
		line += part;
	};
	switch (d.state) {
		case kStateRunning: {
			add(d.phase.empty() ? StateName(d.state) : d.phase);
			if (d.percent >= 0 && d.phase == "Downloading") {
				char percent[16];
				snprintf(percent, sizeof(percent), "%.1f %%", d.percent);
				add(percent);
			}
			if (d.total > 0)
				add(SizeString(d.total));
			add(SpeedString(d.speed));
			add(EtaString(d.eta));
			break;
		}
		case kStateScheduled: {
			char when[64];
			struct tm local;
			localtime_r(&d.startAt, &local);
			strftime(when, sizeof(when), "%a %e %b, %H:%M", &local);
			add(std::string(B_TRANSLATE("Starts")) + " " + when);
			break;
		}
		case kStateFailed:
			add(d.error.empty() ? StateName(d.state) : d.error);
			break;
		case kStateDone:
			if (!d.files.empty()) {
				std::string name = d.files.back();
				size_t slash = name.rfind('/');
				add(slash == std::string::npos ? name : name.substr(slash + 1));
			} else
				add(StateName(d.state));
			break;
		default:
			add(StateName(d.state));
	}
	return line;
}


void
DownloadItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	const Download* d = _Download();
	DrawBackground(owner, frame, IsSelected());
	if (d == NULL)
		return;
	const char* typeName = d->options.type == kTypeAudio ? B_TRANSLATE("Audio")
		: d->options.type == kTypeCommand ? B_TRANSLATE("Command") : B_TRANSLATE("Video");
	DrawThumbnail(owner, frame, fThumbnails->Get(d->thumbnail), DurationString(d->duration));
	float y = frame.top + kPad;
	y = DrawLine(owner, frame, y, d->title.empty() ? d->url : d->title, true, IsSelected());
	std::string second = typeName;
	if (!d->uploader.empty())
		second += "  " + d->uploader;
	y = DrawLine(owner, frame, y, second, false, IsSelected());

	if (d->state == kStateRunning && d->percent >= 0) {
		// a progress bar in the system's look, then the status beside it
		float left = frame.left + kPad * 2 + ThumbWidth(1);
		BRect bar(left, y + 1, std::min(frame.right - kPad, left + 160), y + 11);
		rgb_color base = ui_color(B_PANEL_BACKGROUND_COLOR);
		be_control_look->DrawStatusBar(owner, bar, frame, base,
			ui_color(B_STATUS_BAR_COLOR), bar.left + bar.Width() * d->percent / 100);
		BRect rest = frame;
		rest.left = bar.right + kPad - kPad * 2 - ThumbWidth(1);
		DrawLine(owner, rest, y - 2, DownloadStatusLine(*d), false, IsSelected(), true);
	} else
		DrawLine(owner, frame, y, DownloadStatusLine(*d), false, IsSelected(),
			d->state != kStateFailed);
}
