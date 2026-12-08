// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "TemplatesWindow.h"

#include "Messages.h"

#include <Button.h>
#include <Catalog.h>
#include <LayoutBuilder.h>
#include <ListView.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TemplatesWindow"

enum {
	kMsgSelect = 'sele',
	kMsgNew = 'new ',
	kMsgDelete = 'dele',
	kMsgEdited = 'edtd'
};


// sends a message when its text changes, as BTextControl does
class ArgsView : public BTextView {
public:
	ArgsView() : BTextView("args") {}

protected:
	void InsertText(const char* text, int32 length, int32 offset,
		const text_run_array* runs) override
	{
		BTextView::InsertText(text, length, offset, runs);
		_Changed();
	}

	void DeleteText(int32 from, int32 to) override
	{
		BTextView::DeleteText(from, to);
		_Changed();
	}

private:
	void _Changed()
	{
		if (Window() != NULL)
			Window()->PostMessage(kMsgEdited);
	}
};


TemplatesWindow::TemplatesWindow(BMessenger target, const std::vector<CommandTemplate>& templates)
	:
	BWindow(BRect(0, 0, 640, 360), B_TRANSLATE("Command templates"), B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fTemplates(templates),
	fShown(-1)
{
	fList = new BListView("list");
	fList->SetSelectionMessage(new BMessage(kMsgSelect));
	fName = new BTextControl("name", B_TRANSLATE("Name:"), "", NULL);
	fName->SetModificationMessage(new BMessage(kMsgEdited));
	fArgs = new ArgsView();
	fArgs->SetFontAndColor(be_fixed_font);
	fArgs->SetWordWrap(true);
	fDelete = new BButton("delete", B_TRANSLATE("Delete"), new BMessage(kMsgDelete));

	// names on the left, the options (the long part) get the room
	float em = be_plain_font->StringWidth("m");
	BScrollView* listScroll = new BScrollView("listScroll", fList, 0, false, true);
	listScroll->SetExplicitPreferredSize(BSize(em * 16, B_SIZE_UNSET));
	listScroll->SetExplicitMaxSize(BSize(em * 22, B_SIZE_UNLIMITED));
	BScrollView* argsScroll = new BScrollView("argsScroll", fArgs, 0, false, true);
	argsScroll->SetExplicitMinSize(BSize(em * 24, be_fixed_font->Size() * 8));
	BLayoutBuilder::Group<>(this, B_HORIZONTAL)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 1)
			.Add(listScroll)
			.AddGroup(B_HORIZONTAL)
				.Add(new BButton("new", B_TRANSLATE("New"), new BMessage(kMsgNew)))
				.Add(fDelete)
				.AddGlue()
			.End()
		.End()
		.AddGroup(B_VERTICAL, B_USE_SMALL_SPACING, 2)
			.Add(fName)
			.Add(new BStringView("argsLabel", B_TRANSLATE("yt-dlp options:")))
			.Add(argsScroll)
		.End();

	_FillList();
	if (!fTemplates.empty())
		fList->Select(0);
	_ShowSelected();
	CenterOnScreen();
}


bool
TemplatesWindow::QuitRequested()
{
	_StoreEdits();
	_Send();
	BMessage closed(kMsgWindowClosed);
	closed.AddPointer("window", this);
	fTarget.SendMessage(&closed);
	return true;
}


void
TemplatesWindow::_FillList()
{
	while (BListItem* item = fList->RemoveItem((int32)0))
		delete item;
	for (const CommandTemplate& t : fTemplates)
		fList->AddItem(new BStringItem(t.name.c_str()));
}


void
TemplatesWindow::_ShowSelected()
{
	fShown = fList->CurrentSelection();
	bool any = fShown >= 0 && fShown < (int32)fTemplates.size();
	fName->SetEnabled(any);
	fArgs->MakeEditable(any);
	fDelete->SetEnabled(any);
	// set the texts without them counting as edits
	int32 shown = fShown;
	fShown = -1;
	fName->SetText(any ? fTemplates[shown].name.c_str() : "");
	fArgs->SetText(any ? fTemplates[shown].args.c_str() : "");
	fShown = shown;
}


void
TemplatesWindow::_StoreEdits()
{
	if (fShown < 0 || fShown >= (int32)fTemplates.size())
		return;
	BString name(fName->Text());
	name.Trim();
	if (!name.IsEmpty())
		fTemplates[fShown].name = name.String();
	fTemplates[fShown].args = fArgs->Text();
	BStringItem* item = static_cast<BStringItem*>(fList->ItemAt(fShown));
	if (item != NULL && name != item->Text()) {
		item->SetText(fTemplates[fShown].name.c_str());
		fList->InvalidateItem(fShown);
	}
}


void
TemplatesWindow::_Send()
{
	BMessage changed(kMsgTemplatesChanged);
	changed.AddString("templates", SaveTemplates(fTemplates).c_str());
	fTarget.SendMessage(&changed);
}


void
TemplatesWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgSelect:
			_ShowSelected();
			break;
		case kMsgEdited:
			if (fShown >= 0) {
				_StoreEdits();
				_Send();
			}
			break;
		case kMsgNew:
			fTemplates.push_back({B_TRANSLATE("New template"), "-f \"bv*+ba/b\""});
			fList->AddItem(new BStringItem(fTemplates.back().name.c_str()));
			fList->Select(fList->CountItems() - 1);
			_Send();
			fName->MakeFocus();
			fName->TextView()->SelectAll();
			break;
		case kMsgDelete: {
			int32 index = fList->CurrentSelection();
			if (index < 0 || index >= (int32)fTemplates.size())
				break;
			fShown = -1;
			fTemplates.erase(fTemplates.begin() + index);
			delete fList->RemoveItem(index);
			if (fList->CountItems() > 0)
				fList->Select(std::min(index, fList->CountItems() - 1));
			_ShowSelected();
			_Send();
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}
