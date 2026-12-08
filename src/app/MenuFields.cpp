// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "MenuFields.h"

#include <Catalog.h>
#include <MenuItem.h>
#include <PopUpMenu.h>

#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "MenuFields"


BMenuField*
ChoiceField(const char* name, const char* label, const Choice* choices, int count,
	uint32 what)
{
	BPopUpMenu* menu = new BPopUpMenu(name);
	for (int i = 0; i < count; i++) {
		BMessage* message = new BMessage(what);
		message->AddString("value", choices[i].value);
		menu->AddItem(new BMenuItem(choices[i].label, message));
	}
	if (count > 0)
		menu->ItemAt(0)->SetMarked(true);
	return new BMenuField(name, label, menu);
}


void
MarkChoice(BMenuField* field, const char* value)
{
	BMenu* menu = field->Menu();
	for (int32 i = 0; i < menu->CountItems(); i++) {
		BMenuItem* item = menu->ItemAt(i);
		item->SetMarked(strcmp(value, item->Message()->GetString("value", "")) == 0);
	}
	if (menu->FindMarked() == NULL && menu->CountItems() > 0)
		menu->ItemAt(0)->SetMarked(true);
}


BString
ChoiceValue(BMenuField* field)
{
	BMenuItem* item = field->Menu()->FindMarked();
	return item != NULL && item->Message() != NULL
		? item->Message()->GetString("value", "") : "";
}


BMenuField*
ContainerField(const char* label, uint32 what)
{
	const Choice choices[] = {{"", B_TRANSLATE("As it comes")}, {"mp4", "MP4"},
		{"webm", "WebM"}, {"mkv", "Matroska"}};
	return ChoiceField("container", label, choices, 4, what);
}


BMenuField*
AudioFormatField(const char* label, uint32 what)
{
	const Choice choices[] = {{"", B_TRANSLATE("As it comes")}, {"mp3", "MP3"},
		{"m4a", "M4A (AAC)"}, {"opus", "Opus"}, {"flac", "FLAC"}, {"wav", "WAV"}};
	return ChoiceField("audioFormat", label, choices, 6, what);
}
