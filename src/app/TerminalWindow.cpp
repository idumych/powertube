// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#include "TerminalWindow.h"

#include "Messages.h"

#include <Button.h>
#include <Catalog.h>
#include <Directory.h>
#include <LayoutBuilder.h>
#include <MenuField.h>
#include <MenuItem.h>
#include <MessageRunner.h>
#include <PopUpMenu.h>
#include <ScrollBar.h>
#include <ScrollView.h>
#include <StringView.h>
#include <TextControl.h>
#include <TextView.h>

#include <cstring>

#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TerminalWindow"

enum {
	kMsgRun = 'run ',
	kMsgTerminalPoll = 'tpol',
	kMsgInsertTemplate = 'itmp',
	kMsgClear = 'cler'
};

static const int32 kMaxOutput = 256 * 1024;


static BTextView*
OutputView(const char* name)
{
	BTextView* view = new BTextView(name);
	view->MakeEditable(false);
	view->SetStylable(false);
	view->SetFontAndColor(be_fixed_font);
	view->SetWordWrap(true);
	return view;
}


TerminalWindow::TerminalWindow(BMessenger target, const AppSettings& settings,
	const std::vector<CommandTemplate>& templates)
	:
	BWindow(BRect(0, 0, 640, 420), B_TRANSLATE("Terminal"), B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS),
	fTarget(target),
	fSettings(settings),
	fTemplates(templates),
	fPoll(NULL)
{
	fArgs = new BTextControl("args", "yt-dlp", "--help", new BMessage(kMsgRun));
	fRun = new BButton("run", B_TRANSLATE("Run"), new BMessage(kMsgRun));
	BPopUpMenu* menu = new BPopUpMenu(B_TRANSLATE("Templates"), true, false);
	for (size_t i = 0; i < fTemplates.size(); i++) {
		BMessage* message = new BMessage(kMsgInsertTemplate);
		message->AddInt32("index", i);
		menu->AddItem(new BMenuItem(fTemplates[i].name.c_str(), message));
	}
	menu->SetRadioMode(false);
	menu->SetLabelFromMarked(false);
	BMenuField* insert = new BMenuField("insert", NULL, menu);
	fOutput = OutputView("output");

	BString folder;
	folder.SetToFormat(B_TRANSLATE("Runs in %s"), fSettings.commandFolder.String());

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_SMALL_SPACING)
		.SetInsets(B_USE_WINDOW_SPACING)
		.AddGroup(B_HORIZONTAL, B_USE_SMALL_SPACING)
			.Add(fArgs, 1)
			.Add(insert, 0)
			.Add(fRun)
		.End()
		.Add(new BScrollView("outputScroll", fOutput, 0, false, true))
		.AddGroup(B_HORIZONTAL)
			.Add(new BStringView("folder", folder))
			.AddGlue()
			.Add(new BButton("clear", B_TRANSLATE("Clear"), new BMessage(kMsgClear)))
		.End();

	SetDefaultButton(fRun);
	fArgs->MakeFocus();
	fArgs->TextView()->SelectAll();
	CenterOnScreen();
}


TerminalWindow::~TerminalWindow()
{
	delete fPoll;
	if (fJob)
		fJob->Stop();
}


bool
TerminalWindow::QuitRequested()
{
	BMessage closed(kMsgWindowClosed);
	closed.AddPointer("window", this);
	fTarget.SendMessage(&closed);
	return true;
}


void
TerminalWindow::_Append(const std::string& text)
{
	fOutput->Insert(fOutput->TextLength(), text.c_str(), text.size());
	if (fOutput->TextLength() > kMaxOutput)
		fOutput->Delete(0, fOutput->TextLength() - kMaxOutput);
	fOutput->ScrollToOffset(fOutput->TextLength());
}


void
TerminalWindow::_Run()
{
	if (fJob) {
		fJob->Stop();
		return;
	}
	std::vector<std::string> args = SplitArgs(fArgs->Text());
	ToolSettings tool = fSettings.Tool();
	args.insert(args.begin(), tool.command.begin(), tool.command.end());
	_Append("$ " + JoinArgs(args) + "\n");
	create_directory(fSettings.commandFolder, 0755);
	fJob = std::make_unique<Job>();
	fJob->Start(args, fSettings.commandFolder.String());
	fRun->SetLabel(B_TRANSLATE("Stop"));
	BMessage poll(kMsgTerminalPoll);
	fPoll = new BMessageRunner(BMessenger(this), &poll, 200000);
}


void
TerminalWindow::_Finished()
{
	int status = -1;
	fJob->Done(&status);
	for (const std::string& line : fJob->TakeLines())
		_Append(line + "\n");
	BString end;
	if (fJob->Stopped())
		end = B_TRANSLATE("(stopped)");
	else if (status == 127)
		end = B_TRANSLATE("(yt-dlp couldn't be started: is Python 3 installed?)");
	else
		end.SetToFormat(B_TRANSLATE("(finished with status %d)"), status);
	_Append(std::string(end.String()) + "\n\n");
	fJob.reset();
	delete fPoll;
	fPoll = NULL;
	fRun->SetLabel(B_TRANSLATE("Run"));
}


void
TerminalWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgRun:
			_Run();
			break;
		case kMsgTerminalPoll:
			if (!fJob)
				break;
			if (fJob->Done())
				_Finished();
			else {
				std::string text;
				for (const std::string& line : fJob->TakeLines())
					text += line + "\n";
				if (!text.empty())
					_Append(text);
			}
			break;
		case kMsgInsertTemplate: {
			int32 index = message->GetInt32("index", -1);
			if (index >= 0 && index < (int32)fTemplates.size()) {
				BString args = fTemplates[index].args.c_str();
				args << " ";
				fArgs->SetText(args);
				fArgs->MakeFocus();
				fArgs->TextView()->Select(args.Length(), args.Length());
			}
			break;
		}
		case kMsgClear:
			fOutput->SetText("");
			break;
		default:
			BWindow::MessageReceived(message);
	}
}


LogWindow::LogWindow(BMessenger target, int id, const char* title)
	:
	BWindow(BRect(0, 0, 620, 380), title, B_TITLED_WINDOW,
		B_ASYNCHRONOUS_CONTROLS | B_AUTO_UPDATE_SIZE_LIMITS | B_CLOSE_ON_ESCAPE),
	fTarget(target)
{
	BString windowTitle;
	windowTitle.SetToFormat(B_TRANSLATE("Log: %s"), title);
	SetTitle(windowTitle);
	fText = OutputView("log");
	BLayoutBuilder::Group<>(this, B_VERTICAL)
		.Add(new BScrollView("logScroll", fText, 0, false, true, B_NO_BORDER));
	CenterOnScreen();
}


bool
LogWindow::QuitRequested()
{
	BMessage closed(kMsgWindowClosed);
	closed.AddPointer("window", this);
	fTarget.SendMessage(&closed);
	return true;
}


void
LogWindow::SetLog(const char* log)
{
	if (strcmp(fText->Text(), log) == 0)
		return;
	// follow the end only if it was showing the end
	BScrollBar* bar = fText->ScrollBar(B_VERTICAL);
	float min, max;
	if (bar != NULL)
		bar->GetRange(&min, &max);
	bool atEnd = bar == NULL || bar->Value() >= max - 2;
	fText->SetText(log);
	if (atEnd)
		fText->ScrollToOffset(fText->TextLength());
}


void
LogWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgShowLog: {
			const char* log;
			if (message->FindString("log", &log) == B_OK)
				SetLog(log);
			break;
		}
		default:
			BWindow::MessageReceived(message);
	}
}
