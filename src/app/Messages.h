// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#pragma once

#include <SupportDefs.h>

#define APP_SIGNATURE "application/x-vnd.PowerTube"
#define APP_TITLE "Power Tube"

enum {
	// main window
	kMsgGo = 'go  ',
	kMsgStop = 'stop',
	kMsgPoll = 'poll',
	kMsgFocusInput = 'fcin',
	kMsgPasteAndGo = 'pago',
	kMsgSelectAll = 'slal',
	kMsgDownloadVideo = 'dlvi',
	kMsgDownloadAudio = 'dlau',
	kMsgDownloadCommand = 'dlcm',
	kMsgQuickVideo = 'qkvi',
	kMsgQuickAudio = 'qkau',
	kMsgCopyLink = 'cpln',
	kMsgOpenPage = 'oppg',
	kMsgResultSelected = 'rsel',
	kMsgResultInvoked = 'rinv',

	// downloads
	kMsgAddDownloads = 'addl',     // "download" (flattened Download JSON strings)
	kMsgCancel = 'cncl',
	kMsgRetry = 'rtry',
	kMsgRemove = 'rmve',
	kMsgStartNow = 'stnw',
	kMsgOpenFile = 'opfl',
	kMsgShowInTracker = 'shtr',
	kMsgTrashFile = 'trsh',
	kMsgShowLog = 'shlg',
	kMsgClearHistory = 'clhs',
	kMsgQueueSelected = 'qsel',
	kMsgHistorySelected = 'hsel',
	kMsgHistoryInvoked = 'hinv',
	kMsgHistoryFilter = 'hflt',

	// windows
	kMsgShowSettings = 'stng',
	kMsgSettingsChanged = 'stch',
	kMsgShowTemplates = 'tmpl',
	kMsgTemplatesChanged = 'tmch',
	kMsgShowTerminal = 'term',
	kMsgWindowClosed = 'wcls',     // "window" pointer
	kMsgThumbnail = 'thmb',
	kMsgWebsite = 'webs'
};
