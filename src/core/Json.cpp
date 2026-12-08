// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
#include "Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>


static const Json kNullJson;


class JsonParser {
public:
	JsonParser(const std::string& text) : fText(text), fAt(0) {}

	bool ParseDocument(Json& out)
	{
		if (!_Value(out, 0))
			return false;
		_Space();
		return fAt == fText.size();
	}

private:
	void _Space()
	{
		while (fAt < fText.size() && strchr(" \t\r\n", fText[fAt]) != NULL)
			fAt++;
	}

	bool _Literal(const char* word)
	{
		size_t n = strlen(word);
		if (fText.compare(fAt, n, word) != 0)
			return false;
		fAt += n;
		return true;
	}

	bool _Value(Json& out, int depth)
	{
		if (depth > 200)
			return false;
		_Space();
		if (fAt >= fText.size())
			return false;
		char c = fText[fAt];
		if (c == '{')
			return _Object(out, depth);
		if (c == '[')
			return _Array(out, depth);
		if (c == '"') {
			out.fType = Json::kString;
			return _String(out.fString);
		}
		if (_Literal("true")) {
			out = Json(true);
			return true;
		}
		if (_Literal("false")) {
			out = Json(false);
			return true;
		}
		if (_Literal("null")) {
			out = Json();
			return true;
		}
		// yt-dlp writes Python's NaN and Infinity in some fields
		if (_Literal("NaN") || _Literal("Infinity") || _Literal("-Infinity")) {
			out = Json();
			return true;
		}
		return _Number(out);
	}

	bool _Number(Json& out)
	{
		const char* start = fText.c_str() + fAt;
		char* end = NULL;
		double value = strtod(start, &end);
		if (end == start)
			return false;
		fAt += end - start;
		out = Json(value);
		return true;
	}

	static void _Utf8(std::string& s, unsigned long cp)
	{
		if (cp < 0x80)
			s += (char)cp;
		else if (cp < 0x800) {
			s += (char)(0xC0 | (cp >> 6));
			s += (char)(0x80 | (cp & 0x3F));
		} else if (cp < 0x10000) {
			s += (char)(0xE0 | (cp >> 12));
			s += (char)(0x80 | ((cp >> 6) & 0x3F));
			s += (char)(0x80 | (cp & 0x3F));
		} else {
			s += (char)(0xF0 | (cp >> 18));
			s += (char)(0x80 | ((cp >> 12) & 0x3F));
			s += (char)(0x80 | ((cp >> 6) & 0x3F));
			s += (char)(0x80 | (cp & 0x3F));
		}
	}

	bool _Hex4(unsigned long& cp)
	{
		if (fAt + 4 > fText.size())
			return false;
		cp = 0;
		for (int i = 0; i < 4; i++) {
			char h = fText[fAt++];
			cp <<= 4;
			if (h >= '0' && h <= '9')
				cp |= h - '0';
			else if (h >= 'a' && h <= 'f')
				cp |= h - 'a' + 10;
			else if (h >= 'A' && h <= 'F')
				cp |= h - 'A' + 10;
			else
				return false;
		}
		return true;
	}

	bool _String(std::string& s)
	{
		fAt++;   // the quote
		while (fAt < fText.size()) {
			char c = fText[fAt++];
			if (c == '"')
				return true;
			if (c != '\\') {
				s += c;
				continue;
			}
			if (fAt >= fText.size())
				return false;
			char e = fText[fAt++];
			switch (e) {
				case '"': s += '"'; break;
				case '\\': s += '\\'; break;
				case '/': s += '/'; break;
				case 'b': s += '\b'; break;
				case 'f': s += '\f'; break;
				case 'n': s += '\n'; break;
				case 'r': s += '\r'; break;
				case 't': s += '\t'; break;
				case 'u': {
					unsigned long cp;
					if (!_Hex4(cp))
						return false;
					if (cp >= 0xD800 && cp < 0xDC00 && fText.compare(fAt, 2, "\\u") == 0) {
						fAt += 2;
						unsigned long low;
						if (!_Hex4(low))
							return false;
						if (low >= 0xDC00 && low < 0xE000)
							cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
						else {
							_Utf8(s, 0xFFFD);
							cp = low;
						}
					}
					if (cp >= 0xD800 && cp < 0xE000)
						cp = 0xFFFD;
					_Utf8(s, cp);
					break;
				}
				default:
					return false;
			}
		}
		return false;
	}

	bool _Array(Json& out, int depth)
	{
		out = Json::Array();
		fAt++;
		_Space();
		if (fAt < fText.size() && fText[fAt] == ']') {
			fAt++;
			return true;
		}
		while (true) {
			Json item;
			if (!_Value(item, depth + 1))
				return false;
			out.fArray.push_back(std::move(item));
			_Space();
			if (fAt >= fText.size())
				return false;
			char c = fText[fAt++];
			if (c == ']')
				return true;
			if (c != ',')
				return false;
		}
	}

	bool _Object(Json& out, int depth)
	{
		out = Json::Object();
		fAt++;
		_Space();
		if (fAt < fText.size() && fText[fAt] == '}') {
			fAt++;
			return true;
		}
		while (true) {
			_Space();
			if (fAt >= fText.size() || fText[fAt] != '"')
				return false;
			std::string key;
			if (!_String(key))
				return false;
			_Space();
			if (fAt >= fText.size() || fText[fAt++] != ':')
				return false;
			Json value;
			if (!_Value(value, depth + 1))
				return false;
			out.fObject[key] = std::move(value);
			_Space();
			if (fAt >= fText.size())
				return false;
			char c = fText[fAt++];
			if (c == '}')
				return true;
			if (c != ',')
				return false;
		}
	}

	const std::string& fText;
	size_t fAt;
};


bool
Json::Parse(const std::string& text, Json& out)
{
	JsonParser parser(text);
	if (parser.ParseDocument(out))
		return true;
	out = Json();
	return false;
}


static void
WriteString(std::string& out, const std::string& s)
{
	out += '"';
	for (unsigned char c : s) {
		switch (c) {
			case '"': out += "\\\""; break;
			case '\\': out += "\\\\"; break;
			case '\n': out += "\\n"; break;
			case '\r': out += "\\r"; break;
			case '\t': out += "\\t"; break;
			default:
				if (c < 0x20) {
					char buffer[8];
					snprintf(buffer, sizeof(buffer), "\\u%04x", c);
					out += buffer;
				} else
					out += (char)c;
		}
	}
	out += '"';
}


void
Json::_Write(std::string& out) const
{
	switch (fType) {
		case kNull:
			out += "null";
			break;
		case kBool:
			out += fBool ? "true" : "false";
			break;
		case kNumber: {
			char buffer[32];
			if (std::isfinite(fNumber) && fNumber == std::floor(fNumber)
				&& std::fabs(fNumber) < 1e15)
				snprintf(buffer, sizeof(buffer), "%.0f", fNumber);
			else if (std::isfinite(fNumber))
				snprintf(buffer, sizeof(buffer), "%.17g", fNumber);
			else
				strcpy(buffer, "null");
			out += buffer;
			break;
		}
		case kString:
			WriteString(out, fString);
			break;
		case kArray: {
			out += '[';
			bool first = true;
			for (const Json& item : fArray) {
				if (!first)
					out += ',';
				first = false;
				item._Write(out);
			}
			out += ']';
			break;
		}
		case kObject: {
			out += '{';
			bool first = true;
			for (const auto& [key, value] : fObject) {
				if (!first)
					out += ',';
				first = false;
				WriteString(out, key);
				out += ':';
				value._Write(out);
			}
			out += '}';
			break;
		}
	}
}


std::string
Json::Write() const
{
	std::string out;
	_Write(out);
	return out;
}


const Json&
Json::operator[](const std::string& key) const
{
	if (fType != kObject)
		return kNullJson;
	auto found = fObject.find(key);
	return found == fObject.end() ? kNullJson : found->second;
}


const Json&
Json::operator[](size_t index) const
{
	if (fType != kArray || index >= fArray.size())
		return kNullJson;
	return fArray[index];
}


bool
Json::Has(const std::string& key) const
{
	return fType == kObject && fObject.count(key) > 0;
}


std::string
Json::Str(const std::string& key, const std::string& fallback) const
{
	const Json& value = (*this)[key];
	return value.fType == kString ? value.fString : fallback;
}


double
Json::Num(const std::string& key, double fallback) const
{
	const Json& value = (*this)[key];
	return value.fType == kNumber ? value.fNumber : fallback;
}


bool
Json::Bool(const std::string& key, bool fallback) const
{
	const Json& value = (*this)[key];
	return value.fType == kBool ? value.fBool : fallback;
}


size_t
Json::Size() const
{
	if (fType == kArray)
		return fArray.size();
	if (fType == kObject)
		return fObject.size();
	return 0;
}


Json&
Json::Set(const std::string& key, const Json& value)
{
	if (fType != kObject)
		*this = Object();
	fObject[key] = value;
	return *this;
}


Json&
Json::Push(const Json& value)
{
	if (fType != kArray)
		*this = Array();
	fArray.push_back(value);
	return *this;
}
