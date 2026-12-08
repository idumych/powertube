// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
//
// Pop-up menus whose items each carry a "value" string, as the download and
// settings windows use them, and the two lists they share.
#pragma once

#include <MenuField.h>
#include <String.h>

struct Choice {
	const char* value;
	const char* label;
};

// Items send `what` with their "value"; the first one is marked
BMenuField* ChoiceField(const char* name, const char* label, const Choice* choices,
	int count, uint32 what);
void MarkChoice(BMenuField* field, const char* value);   // the first if none matches
BString ChoiceValue(BMenuField* field);

BMenuField* ContainerField(const char* label, uint32 what);     // "", mp4, webm, mkv
BMenuField* AudioFormatField(const char* label, uint32 what);   // "", mp3, m4a, ...
