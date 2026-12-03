/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "LspProtocol.h"

#include <algorithm>
#include <cmath>
#include <utility>


namespace HiLo {


static JsonValue
StringArray(const std::vector<std::string>& strings)
{
	JsonValue array = JsonValue::Array();
	for (const std::string& string : strings)
		array.Append(JsonValue::String(string));
	return array;
}


static std::vector<std::string>
StringsOf(const JsonValue* array)
{
	std::vector<std::string> strings;
	if (array == nullptr)
		return strings;
	for (size_t index = 0; index < array->Size(); index++) {
		if (array->At(index).IsString())
			strings.push_back(array->At(index).AsString());
	}
	return strings;
}


// Whether a "...Provider" capability is given: true or an options object.
static bool
HasProvider(const JsonValue& capabilities, const char* name)
{
	const JsonValue* provider = capabilities.Find(name);
	if (provider == nullptr)
		return false;
	return provider->IsObject() || (provider->IsBool() && provider->AsBool());
}


static bool
IsIndex(const JsonValue* value)
{
	if (value == nullptr || !value->IsNumber())
		return false;
	double number = value->AsNumber();
	return number >= 0 && number <= 2147483647.0
		&& number == std::floor(number);
}


static bool
ParsePosition(const JsonValue* value, LspPosition& position)
{
	if (value == nullptr || !value->IsObject())
		return false;
	const JsonValue* line = value->Find("line");
	const JsonValue* character = value->Find("character");
	if (!IsIndex(line) || !IsIndex(character))
		return false;
	position.line = static_cast<int32_t>(line->AsNumber());
	position.character = static_cast<int32_t>(character->AsNumber());
	return true;
}


static bool
ParseRange(const JsonValue* value, LspRange& range)
{
	return value != nullptr && value->IsObject()
		&& ParsePosition(value->Find("start"), range.start)
		&& ParsePosition(value->Find("end"), range.end);
}


static int
HexValue(char digit)
{
	if (digit >= '0' && digit <= '9')
		return digit - '0';
	if (digit >= 'a' && digit <= 'f')
		return digit - 'a' + 10;
	if (digit >= 'A' && digit <= 'F')
		return digit - 'A' + 10;
	return -1;
}


// The length of the UTF-8 sequence at offset, or 1 for a malformed byte;
// supplementary tells whether it encodes a code point beyond U+FFFF, which
// takes two UTF-16 code units.
static size_t
SequenceLength(const std::string& text, size_t offset, bool& supplementary)
{
	supplementary = false;
	unsigned char lead = static_cast<unsigned char>(text[offset]);
	size_t length;
	if (lead < 0x80)
		return 1;
	else if (lead >= 0xc2 && lead <= 0xdf)
		length = 2;
	else if (lead >= 0xe0 && lead <= 0xef)
		length = 3;
	else if (lead >= 0xf0 && lead <= 0xf4)
		length = 4;
	else
		return 1;

	if (offset + length > text.size())
		return 1;
	for (size_t index = 1; index < length; index++) {
		if ((static_cast<unsigned char>(text[offset + index]) & 0xc0) != 0x80)
			return 1;
	}

	// Overlong forms, surrogates and code points beyond U+10FFFF.
	unsigned char second = static_cast<unsigned char>(text[offset + 1]);
	if ((lead == 0xe0 && second < 0xa0) || (lead == 0xed && second >= 0xa0)
		|| (lead == 0xf0 && second < 0x90)
		|| (lead == 0xf4 && second >= 0x90)) {
		return 1;
	}
	supplementary = length == 4;
	return length;
}


// The characters of one UTF-8 sequence in the encoding.
static int32_t
SequenceUnits(size_t length, bool supplementary, LspPositionEncoding encoding)
{
	switch (encoding) {
		case LspPositionEncoding::Utf8:
			return static_cast<int32_t>(length);
		case LspPositionEncoding::Utf16:
			return supplementary ? 2 : 1;
		case LspPositionEncoding::Utf32:
			break;
	}
	return 1;
}


const char*
LspPositionEncodingName(LspPositionEncoding encoding)
{
	switch (encoding) {
		case LspPositionEncoding::Utf8:
			return "utf-8";
		case LspPositionEncoding::Utf16:
			return "utf-16";
		case LspPositionEncoding::Utf32:
			return "utf-32";
	}
	return "utf-16";
}


std::string
LspFileUri(const std::string& path)
{
	static const char kHexDigits[] = "0123456789ABCDEF";
	std::string uri = "file://";
	for (char character : path) {
		unsigned char byte = static_cast<unsigned char>(character);
		if ((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z')
			|| (byte >= '0' && byte <= '9') || byte == '-' || byte == '.'
			|| byte == '_' || byte == '~' || byte == '/') {
			uri += character;
		} else {
			uri += '%';
			uri += kHexDigits[byte >> 4];
			uri += kHexDigits[byte & 0xf];
		}
	}
	return uri;
}


bool
LspPathFromUri(const std::string& uri, std::string& path)
{
	std::string scheme = uri.substr(0, 7);
	for (char& character : scheme) {
		if (character >= 'A' && character <= 'Z')
			character += 'a' - 'A';
	}
	if (scheme != "file://")
		return false;

	std::string rest = uri.substr(7);
	if (rest.compare(0, 10, "localhost/") == 0)
		rest.erase(0, 9);
	if (rest.empty() || rest[0] != '/')
		return false;

	std::string decoded;
	for (size_t index = 0; index < rest.size(); index++) {
		if (rest[index] != '%') {
			decoded += rest[index];
			continue;
		}
		if (index + 2 >= rest.size())
			return false;
		int high = HexValue(rest[index + 1]);
		int low = HexValue(rest[index + 2]);
		if (high < 0 || low < 0 || (high == 0 && low == 0))
			return false;
		decoded += static_cast<char>(high * 16 + low);
		index += 2;
	}
	path = decoded;
	return true;
}


const std::vector<std::string>&
LspStandardTokenTypes()
{
	static const std::vector<std::string> kTypes = {
		"namespace", "type", "class", "enum", "interface", "struct",
		"typeParameter", "parameter", "variable", "property", "enumMember",
		"event", "function", "method", "macro", "keyword", "modifier",
		"comment", "string", "number", "regexp", "operator", "decorator"
	};
	return kTypes;
}


const std::vector<std::string>&
LspStandardTokenModifiers()
{
	static const std::vector<std::string> kModifiers = {
		"declaration", "definition", "readonly", "static", "deprecated",
		"abstract", "async", "modification", "documentation",
		"defaultLibrary"
	};
	return kModifiers;
}


JsonValue
LspInitializeParams(int64_t processId, const std::string& rootDirectory,
	const std::string& clientVersion)
{
	std::string rootUri = LspFileUri(rootDirectory);
	std::string folderName = rootDirectory;
	while (folderName.size() > 1 && folderName.back() == '/')
		folderName.pop_back();
	size_t slash = folderName.rfind('/');
	if (slash != std::string::npos && folderName.size() > 1)
		folderName.erase(0, slash + 1);

	JsonValue encodings = StringArray({ "utf-8", "utf-16" });

	JsonValue general = JsonValue::Object();
	general.Set("positionEncodings", encodings);

	JsonValue synchronization = JsonValue::Object();
	synchronization.Set("dynamicRegistration", JsonValue::Bool(false));
	synchronization.Set("didSave", JsonValue::Bool(true));
	synchronization.Set("willSave", JsonValue::Bool(false));
	synchronization.Set("willSaveWaitUntil", JsonValue::Bool(false));

	JsonValue diagnostics = JsonValue::Object();
	diagnostics.Set("relatedInformation", JsonValue::Bool(false));
	diagnostics.Set("versionSupport", JsonValue::Bool(true));

	JsonValue full = JsonValue::Object();
	full.Set("delta", JsonValue::Bool(true));
	JsonValue requests = JsonValue::Object();
	requests.Set("range", JsonValue::Bool(false));
	requests.Set("full", full);
	JsonValue semanticTokens = JsonValue::Object();
	semanticTokens.Set("dynamicRegistration", JsonValue::Bool(false));
	semanticTokens.Set("requests", requests);
	semanticTokens.Set("tokenTypes", StringArray(LspStandardTokenTypes()));
	semanticTokens.Set("tokenModifiers",
		StringArray(LspStandardTokenModifiers()));
	semanticTokens.Set("formats", StringArray({ "relative" }));
	semanticTokens.Set("overlappingTokenSupport", JsonValue::Bool(false));
	semanticTokens.Set("multilineTokenSupport", JsonValue::Bool(false));

	JsonValue hover = JsonValue::Object();
	hover.Set("contentFormat", StringArray({ "markdown", "plaintext" }));
	JsonValue definition = JsonValue::Object();
	definition.Set("linkSupport", JsonValue::Bool(true));
	JsonValue completionItem = JsonValue::Object();
	completionItem.Set("snippetSupport", JsonValue::Bool(false));
	JsonValue completion = JsonValue::Object();
	completion.Set("completionItem", completionItem);

	JsonValue textDocument = JsonValue::Object();
	textDocument.Set("synchronization", synchronization);
	textDocument.Set("publishDiagnostics", diagnostics);
	textDocument.Set("semanticTokens", semanticTokens);
	textDocument.Set("hover", hover);
	textDocument.Set("definition", definition);
	textDocument.Set("completion", completion);

	JsonValue workspace = JsonValue::Object();
	workspace.Set("workspaceFolders", JsonValue::Bool(true));
	workspace.Set("configuration", JsonValue::Bool(true));

	JsonValue window = JsonValue::Object();
	window.Set("workDoneProgress", JsonValue::Bool(false));

	JsonValue capabilities = JsonValue::Object();
	capabilities.Set("general", general);
	capabilities.Set("textDocument", textDocument);
	capabilities.Set("workspace", workspace);
	capabilities.Set("window", window);
	// clangd's extension, from before LSP 3.17 had positionEncodings.
	capabilities.Set("offsetEncoding", encodings);

	JsonValue clientInfo = JsonValue::Object();
	clientInfo.Set("name", JsonValue::String("HiLo"));
	clientInfo.Set("version", JsonValue::String(clientVersion));

	JsonValue folder = JsonValue::Object();
	folder.Set("uri", JsonValue::String(rootUri));
	folder.Set("name", JsonValue::String(folderName));
	JsonValue folders = JsonValue::Array();
	folders.Append(folder);

	JsonValue params = JsonValue::Object();
	params.Set("processId",
		JsonValue::Number(static_cast<double>(processId)));
	params.Set("clientInfo", clientInfo);
	params.Set("rootPath", JsonValue::String(rootDirectory));
	params.Set("rootUri", JsonValue::String(rootUri));
	params.Set("workspaceFolders", folders);
	params.Set("capabilities", capabilities);
	params.Set("trace", JsonValue::String("off"));
	return params;
}


LspServerCapabilities
ParseLspInitializeResult(const JsonValue& result)
{
	LspServerCapabilities parsed;
	if (!result.IsObject())
		return parsed;

	const JsonValue* info = result.Find("serverInfo");
	if (info != nullptr && info->IsObject()) {
		parsed.serverName = info->StringAt("name");
		parsed.serverVersion = info->StringAt("version");
	}

	const JsonValue* capabilities = result.Find("capabilities");
	if (capabilities == nullptr || !capabilities->IsObject())
		capabilities = nullptr;

	std::string encoding;
	if (capabilities != nullptr)
		encoding = capabilities->StringAt("positionEncoding");
	if (encoding.empty())
		encoding = result.StringAt("offsetEncoding");
	if (encoding == "utf-8")
		parsed.positionEncoding = LspPositionEncoding::Utf8;
	else if (encoding == "utf-32")
		parsed.positionEncoding = LspPositionEncoding::Utf32;

	if (capabilities == nullptr)
		return parsed;

	const JsonValue* sync = capabilities->Find("textDocumentSync");
	int kind = 0;
	if (sync != nullptr && sync->IsNumber()) {
		kind = static_cast<int>(sync->AsNumber());
		parsed.openClose = kind == 1 || kind == 2;
	} else if (sync != nullptr && sync->IsObject()) {
		kind = static_cast<int>(sync->NumberAt("change"));
		parsed.openClose = sync->BoolAt("openClose");
		const JsonValue* save = sync->Find("save");
		parsed.save = save != nullptr
			&& (save->IsObject() || (save->IsBool() && save->AsBool()));
	}
	if (kind == 1)
		parsed.textSync = LspTextSync::Full;
	else if (kind == 2)
		parsed.textSync = LspTextSync::Incremental;

	const JsonValue* tokens = capabilities->Find("semanticTokensProvider");
	if (tokens != nullptr && tokens->IsObject()) {
		const JsonValue* legend = tokens->Find("legend");
		if (legend != nullptr && legend->IsObject()) {
			parsed.tokenTypes = StringsOf(legend->Find("tokenTypes"));
			parsed.tokenModifiers = StringsOf(legend->Find("tokenModifiers"));
		}
		const JsonValue* full = tokens->Find("full");
		if (full != nullptr && full->IsObject()) {
			parsed.semanticTokensFull = true;
			parsed.semanticTokensDelta = full->BoolAt("delta");
		} else if (full != nullptr && full->IsBool())
			parsed.semanticTokensFull = full->AsBool();
		const JsonValue* range = tokens->Find("range");
		parsed.semanticTokensRange = range != nullptr
			&& (range->IsObject() || (range->IsBool() && range->AsBool()));
	}

	parsed.hover = HasProvider(*capabilities, "hoverProvider");
	parsed.definition = HasProvider(*capabilities, "definitionProvider");
	parsed.documentSymbol
		= HasProvider(*capabilities, "documentSymbolProvider");
	parsed.completion = HasProvider(*capabilities, "completionProvider");
	return parsed;
}


bool
ParseLspPublishDiagnostics(const JsonValue& params,
	LspPublishedDiagnostics& published, std::string& error)
{
	published = LspPublishedDiagnostics();
	if (!params.IsObject()) {
		error = "the diagnostics are not an object";
		return false;
	}
	published.uri = params.StringAt("uri");
	if (published.uri.empty()) {
		error = "the diagnostics have no document URI";
		return false;
	}
	const JsonValue* list = params.Find("diagnostics");
	if (list == nullptr || !list->IsArray()) {
		error = "the diagnostics of " + published.uri + " are not a list";
		return false;
	}

	if (!LspPathFromUri(published.uri, published.path))
		published.path.clear();
	const JsonValue* version = params.Find("version");
	if (version != nullptr && version->IsNumber()) {
		published.hasVersion = true;
		published.version = static_cast<int64_t>(version->AsNumber());
	}

	for (size_t index = 0; index < list->Size(); index++) {
		const JsonValue& item = list->At(index);
		LspDiagnostic diagnostic;
		const JsonValue* message = item.Find("message");
		if (!ParseRange(item.Find("range"), diagnostic.range)
			|| message == nullptr || !message->IsString()) {
			continue;
		}
		diagnostic.message = message->AsString();
		diagnostic.source = item.StringAt("source");

		int severity = static_cast<int>(item.NumberAt("severity"));
		if (severity >= 1 && severity <= 4)
			diagnostic.severity = static_cast<LspSeverity>(severity);

		const JsonValue* code = item.Find("code");
		if (code != nullptr && code->IsString())
			diagnostic.code = code->AsString();
		else if (code != nullptr && code->IsNumber()) {
			diagnostic.code = code->NumberText().empty()
				? std::to_string(static_cast<long long>(code->AsNumber()))
				: code->NumberText();
		}
		published.diagnostics.push_back(diagnostic);
	}
	return true;
}


bool
ParseLspSemanticTokens(const JsonValue& result, std::vector<uint32_t>& data,
	std::string& resultId, std::string& error)
{
	data.clear();
	resultId.clear();
	if (result.IsNull())
		return true;
	if (!result.IsObject()) {
		error = "the semantic tokens are not an object";
		return false;
	}
	const JsonValue* list = result.Find("data");
	if (list == nullptr || !list->IsArray()) {
		error = "the semantic tokens have no data";
		return false;
	}
	if (list->Size() % 5 != 0) {
		error = "the semantic tokens' data has " + std::to_string(list->Size())
			+ " numbers, not a multiple of five";
		return false;
	}

	data.reserve(list->Size());
	for (size_t index = 0; index < list->Size(); index++) {
		const JsonValue& value = list->At(index);
		double number = value.IsNumber() ? value.AsNumber() : -1;
		if (number < 0 || number > 4294967295.0
			|| number != std::floor(number)) {
			data.clear();
			error = "the semantic tokens' data has an invalid number at "
				"index " + std::to_string(index);
			return false;
		}
		data.push_back(static_cast<uint32_t>(number));
	}
	resultId = result.StringAt("resultId");
	return true;
}


JsonValue
LspTextDocumentPositionParams(const std::string& path,
	const LspPosition& position)
{
	JsonValue document = JsonValue::Object();
	document.Set("uri", JsonValue::String(LspFileUri(path)));
	JsonValue where = JsonValue::Object();
	where.Set("line", JsonValue::Number(position.line));
	where.Set("character", JsonValue::Number(position.character));
	JsonValue params = JsonValue::Object();
	params.Set("textDocument", document);
	params.Set("position", where);
	return params;
}


// One MarkupContent or MarkedString as Markdown.
static std::string
HoverPart(const JsonValue& part)
{
	if (part.IsString())
		return part.AsString();
	if (!part.IsObject())
		return std::string();
	const std::string value = part.StringAt("value");
	if (value.empty() || part.StringAt("kind") == "markdown")
		return value;
	return "```" + part.StringAt("language") + "\n" + value + "\n```";
}


std::string
ParseLspHover(const JsonValue& result)
{
	const JsonValue* contents = result.IsObject()
		? result.Find("contents") : nullptr;
	if (contents == nullptr)
		return std::string();
	if (!contents->IsArray())
		return HoverPart(*contents);

	std::string markdown;
	for (size_t index = 0; index < contents->Size(); index++) {
		const std::string part = HoverPart(contents->At(index));
		if (part.empty())
			continue;
		if (!markdown.empty())
			markdown += "\n\n";
		markdown += part;
	}
	return markdown;
}


std::vector<LspLocation>
ParseLspLocations(const JsonValue& result)
{
	std::vector<const JsonValue*> entries;
	if (result.IsObject())
		entries.push_back(&result);
	else if (result.IsArray()) {
		for (size_t index = 0; index < result.Size(); index++)
			entries.push_back(&result.At(index));
	}

	std::vector<LspLocation> locations;
	for (const JsonValue* entry : entries) {
		if (!entry->IsObject())
			continue;
		// A LocationLink names its target, a Location is one.
		std::string uri = entry->StringAt("targetUri");
		const JsonValue* range = entry->Find("targetSelectionRange");
		if (uri.empty()) {
			uri = entry->StringAt("uri");
			range = entry->Find("range");
		}
		LspLocation location;
		if (LspPathFromUri(uri, location.path)
			&& ParseRange(range, location.range)) {
			locations.push_back(location);
		}
	}
	return locations;
}


std::vector<LspCompletionItem>
ParseLspCompletion(const JsonValue& result)
{
	const JsonValue* list = result.IsObject() ? result.Find("items") : &result;
	if (list == nullptr || !list->IsArray())
		return std::vector<LspCompletionItem>();

	// By sort key, the order the server wants.
	std::vector<std::pair<std::string, LspCompletionItem>> sorted;
	for (size_t index = 0; index < list->Size(); index++) {
		const JsonValue& entry = list->At(index);
		if (!entry.IsObject() || entry.StringAt("label").empty())
			continue;
		LspCompletionItem item;
		item.label = entry.StringAt("label");
		item.detail = entry.StringAt("detail");
		const JsonValue* edit = entry.Find("textEdit");
		if (edit != nullptr && edit->IsObject()
			&& (ParseRange(edit->Find("range"), item.range)
				|| ParseRange(edit->Find("insert"), item.range))) {
			item.hasRange = true;
			item.text = edit->StringAt("newText");
		} else {
			item.text = entry.StringAt("insertText");
			if (item.text.empty())
				item.text = item.label;
		}
		std::string key = entry.StringAt("sortText");
		sorted.emplace_back(key.empty() ? item.label : key, item);
	}
	std::stable_sort(sorted.begin(), sorted.end(),
		[](const std::pair<std::string, LspCompletionItem>& a,
			const std::pair<std::string, LspCompletionItem>& b) {
			return a.first < b.first;
		});

	std::vector<LspCompletionItem> items;
	for (const std::pair<std::string, LspCompletionItem>& entry : sorted)
		items.push_back(entry.second);
	return items;
}


// The line that starts at lineStart, without its '\n'.
static std::string
LineAt(const std::string& text, size_t lineStart)
{
	size_t lineEnd = text.find('\n', lineStart);
	if (lineEnd == std::string::npos)
		lineEnd = text.size();
	return text.substr(lineStart, lineEnd - lineStart);
}


LspPosition
LspPositionFromOffset(const std::string& text, size_t offset,
	LspPositionEncoding encoding)
{
	if (offset > text.size())
		offset = text.size();
	LspPosition position;
	size_t lineStart = 0;
	for (size_t index = 0; index < offset; index++) {
		if (text[index] == '\n') {
			position.line++;
			lineStart = index + 1;
		}
	}
	position.character = LspCharacterFromByte(LineAt(text, lineStart),
		offset - lineStart, encoding);
	return position;
}


size_t
LspOffsetFromPosition(const std::string& text, const LspPosition& position,
	LspPositionEncoding encoding)
{
	size_t lineStart = 0;
	for (int32_t line = 0; line < position.line; line++) {
		const size_t newline = text.find('\n', lineStart);
		if (newline == std::string::npos)
			return text.size();
		lineStart = newline + 1;
	}
	return lineStart + LspByteFromCharacter(LineAt(text, lineStart),
		position.character, encoding);
}


int32_t
LspCharacterFromByte(const std::string& line, size_t byteOffset,
	LspPositionEncoding encoding)
{
	if (byteOffset > line.size())
		byteOffset = line.size();
	if (encoding == LspPositionEncoding::Utf8)
		return static_cast<int32_t>(byteOffset);

	int32_t character = 0;
	size_t offset = 0;
	while (offset < byteOffset) {
		bool supplementary;
		size_t length = SequenceLength(line, offset, supplementary);
		character += SequenceUnits(length, supplementary, encoding);
		offset += length;
	}
	return character;
}


size_t
LspByteFromCharacter(const std::string& line, int32_t character,
	LspPositionEncoding encoding)
{
	size_t offset = 0;
	int32_t count = 0;
	while (offset < line.size()) {
		bool supplementary;
		size_t length = SequenceLength(line, offset, supplementary);
		int32_t units = SequenceUnits(length, supplementary, encoding);
		if (count + units > character)
			break;
		count += units;
		offset += length;
	}
	return offset;
}


} // namespace HiLo
