// Copyright 2026, the Power Tube contributors.
// SPDX-License-Identifier: MIT
//
// A small JSON value, parser and writer: enough for yt-dlp's --dump-json output,
// its progress lines and Power Tube's own queue file. No Haiku headers.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

class Json {
public:
	enum Type { kNull, kBool, kNumber, kString, kArray, kObject };

	Json() = default;
	Json(bool b) : fType(kBool), fBool(b) {}
	Json(double n) : fType(kNumber), fNumber(n) {}
	Json(int n) : fType(kNumber), fNumber(n) {}
	Json(long long n) : fType(kNumber), fNumber((double)n) {}
	Json(const char* s) : fType(kString), fString(s) {}
	Json(const std::string& s) : fType(kString), fString(s) {}
	static Json Array() { Json j; j.fType = kArray; return j; }
	static Json Object() { Json j; j.fType = kObject; return j; }

	// false (and a null value) on malformed input
	static bool Parse(const std::string& text, Json& out);
	std::string Write() const;

	Type GetType() const { return fType; }
	bool IsNull() const { return fType == kNull; }
	bool IsObject() const { return fType == kObject; }
	bool IsArray() const { return fType == kArray; }
	bool IsString() const { return fType == kString; }
	bool IsNumber() const { return fType == kNumber; }

	// typed reads with a fallback for a missing key or another type
	std::string Str(const std::string& key, const std::string& fallback = "") const;
	double Num(const std::string& key, double fallback = 0) const;
	bool Bool(const std::string& key, bool fallback = false) const;
	const Json& operator[](const std::string& key) const;   // null value if missing
	const Json& operator[](size_t index) const;
	bool Has(const std::string& key) const;

	const std::string& AsString() const { return fString; }
	double AsNumber() const { return fNumber; }
	bool AsBool() const { return fBool; }
	size_t Size() const;
	const std::vector<Json>& Items() const { return fArray; }
	const std::map<std::string, Json>& Members() const { return fObject; }

	// building
	Json& Set(const std::string& key, const Json& value);
	Json& Push(const Json& value);

private:
	friend class JsonParser;
	void _Write(std::string& out) const;

	Type fType = kNull;
	bool fBool = false;
	double fNumber = 0;
	std::string fString;
	std::vector<Json> fArray;
	std::map<std::string, Json> fObject;
};
