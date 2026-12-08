// Copyright 2026, the PowerTube contributors.
// SPDX-License-Identifier: MIT
#pragma once

#include "Downloads.h"
#include "Media.h"
#include "Settings.h"
#include "Templates.h"
#include "Thumbnails.h"
#include "YtDlp.h"

#include <Window.h>

#include <map>
#include <memory>

class BButton;
class BListView;
class BMenuField;
class BMessageRunner;
class BStringView;
class BTabView;
class BTextControl;

class MainWindow : public BWindow {
public:
	MainWindow();
	~MainWindow() override;
	bool QuitRequested() override;
	void MessageReceived(BMessage* message) override;
	void MenusBeginning() override;

private:
	BMenuBar* _BuildMenu();
	BView* _BuildResultsTab();
	BView* _BuildQueueTab();
	BView* _BuildHistoryTab();

	void _Go(const BString& text);
	void _StopLookup();
	void _LookupDone();
	void _ShowResults(const std::vector<MediaInfo>& entries, const std::string& listTitle);

	std::vector<MediaInfo> _SelectedResults() const;
	void _Download(DownloadType type, bool ask);
	void _AddDownloads(BMessage* message);

	std::vector<int> _SelectedDownloads() const;   // in the visible tab
	void _RefreshDownloads();
	void _SyncList(BListView* list, const std::vector<int>& ids);
	void _UpdateButtons();
	void _ActOnDownloads(uint32 what);
	void _ClipboardChanged();
	void _CopyText(const BString& text);
	void _ApplySettings(const BMessage* archive);
	void _LoadTemplates();
	void _SaveTemplates();
	void _OpenPage(const std::string& url);

	AppSettings fSettings;
	std::vector<CommandTemplate> fTemplates;
	std::unique_ptr<ThumbnailCache> fThumbnails;
	std::unique_ptr<DownloadManager> fDownloads;
	std::unique_ptr<Job> fLookup;
	YtDlpChooser fYtDlp;
	bool fYtDlpReady = false;     // downloads wait until it's known which yt-dlp runs
	BString fLookupText;
	BString fLastClip;
	BMessageRunner* fPoll;

	BTextControl* fInput;
	BButton* fGo;
	BTabView* fTabs;
	BListView* fResults;
	BStringView* fResultsLabel;
	std::string fListTitle;
	BButton* fAudioButton;
	BButton* fVideoButton;
	BListView* fQueue;
	BButton* fCancelButton;
	BButton* fRetryButton;
	BButton* fStartNowButton;
	BButton* fRemoveButton;
	BButton* fLogButton;
	BListView* fHistory;
	BTextControl* fFilter;
	BMenuField* fTypeFilter;
	BButton* fOpenButton;
	BButton* fTrackerButton;
	BButton* fAgainButton;
	BButton* fTrashButton;
	BButton* fHistoryRemoveButton;

	BWindow* fSettingsWindow;
	BWindow* fTemplatesWindow;
	BWindow* fTerminalWindow;
	std::map<int, BWindow*> fLogWindows;
};
