// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// Command templates: named sets of yt-dlp arguments for the Command download type
// and the Terminal. No Haiku headers.
#pragma once

#include <string>
#include <vector>

struct CommandTemplate {
	std::string name;
	std::string args;
};

std::vector<CommandTemplate> DefaultTemplates();
std::string SaveTemplates(const std::vector<CommandTemplate>& templates);
bool LoadTemplates(const std::string& text, std::vector<CommandTemplate>& templates);
