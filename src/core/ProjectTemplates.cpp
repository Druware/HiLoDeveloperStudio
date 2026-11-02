/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectTemplates.h"

#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
#include <vector>

#include "ProjectFile.h"


namespace HaikuCode {


// Template texts. %NAME% is the project name, %SIGNATURE% the application
// signature, %IDENTIFIER% the name with '-' replaced by '_' and %GUARD% that
// identifier in upper case. Include lines are split after '<' so that a
// search for Haiku headers in src/core does not find them.

static const char* kApplicationMain =
	"/*\n"
	" * %NAME%\n"
	" * Created by HaikuCode.\n"
	" */\n"
	"\n"
	"\n"
	"#include <" "Application.h>\n"
	"#include <" "LayoutBuilder.h>\n"
	"#include <" "StringView.h>\n"
	"#include <" "Window.h>\n"
	"\n"
	"\n"
	"static const char* kSignature = \"%SIGNATURE%\";\n"
	"\n"
	"\n"
	"int\n"
	"main()\n"
	"{\n"
	"\tBApplication application(kSignature);\n"
	"\n"
	"\tBWindow* window = new BWindow(BRect(100, 100, 400, 200), "
		"\"%NAME%\",\n"
	"\t\tB_TITLED_WINDOW, B_QUIT_ON_WINDOW_CLOSE "
		"| B_AUTO_UPDATE_SIZE_LIMITS);\n"
	"\tBStringView* label = new BStringView(\"label\", "
		"\"Hello from %NAME%!\");\n"
	"\tBLayoutBuilder::Group<>(window, B_VERTICAL)\n"
	"\t\t.SetInsets(B_USE_WINDOW_SPACING)\n"
	"\t\t.Add(label);\n"
	"\twindow->Show();\n"
	"\n"
	"\tapplication.Run();\n"
	"\treturn 0;\n"
	"}\n";

static const char* kApplicationResources =
	"/*\n"
	" * %NAME%\n"
	" * Created by HaikuCode.\n"
	" */\n"
	"\n"
	"resource app_signature \"%SIGNATURE%\";\n"
	"\n"
	"resource app_version {\n"
	"\tmajor  = 0,\n"
	"\tmiddle = 1,\n"
	"\tminor  = 0,\n"
	"\n"
	"\tvariety = B_APPV_DEVELOPMENT,\n"
	"\tinternal = 0,\n"
	"\n"
	"\tshort_info = \"%NAME%\",\n"
	"\tlong_info = \"%NAME%, created by HaikuCode.\"\n"
	"};\n"
	"\n"
	"resource app_flags B_SINGLE_LAUNCH;\n";

static const char* kToolMain =
	"/*\n"
	" * %NAME%\n"
	" * Created by HaikuCode.\n"
	" */\n"
	"\n"
	"\n"
	"#include <stdio.h>\n"
	"\n"
	"\n"
	"int\n"
	"main()\n"
	"{\n"
	"\tprintf(\"Hello from %NAME%!\\n\");\n"
	"\treturn 0;\n"
	"}\n";

static const char* kLibraryHeader =
	"/*\n"
	" * %NAME%\n"
	" * Created by HaikuCode.\n"
	" */\n"
	"#ifndef %GUARD%_H\n"
	"#define %GUARD%_H\n"
	"\n"
	"\n"
	"#ifdef __cplusplus\n"
	"extern \"C\" {\n"
	"#endif\n"
	"\n"
	"\n"
	"int %IDENTIFIER%_version();\n"
	"\n"
	"\n"
	"#ifdef __cplusplus\n"
	"}\n"
	"#endif\n"
	"\n"
	"\n"
	"#endif // %GUARD%_H\n";

static const char* kLibrarySource =
	"/*\n"
	" * %NAME%\n"
	" * Created by HaikuCode.\n"
	" */\n"
	"\n"
	"\n"
	"#include \"%NAME%.h\"\n"
	"\n"
	"\n"
	"int\n"
	"%IDENTIFIER%_version()\n"
	"{\n"
	"\treturn 1;\n"
	"}\n";


struct TemplateFile {
	std::string		path;
	const char*		text;
};


static bool
IsValidName(const std::string& name)
{
	if (name.empty() || !isalpha((unsigned char)name[0]))
		return false;
	for (char c : name) {
		if (!isalnum((unsigned char)c) && c != '_' && c != '-')
			return false;
	}
	return true;
}


static std::string
Substitute(const char* text, const TemplateOptions& options,
	const std::string& signature)
{
	std::string identifier = options.name;
	for (char& c : identifier) {
		if (c == '-')
			c = '_';
	}
	std::string guard = identifier;
	for (char& c : guard)
		c = (char)toupper((unsigned char)c);

	const std::pair<const char*, const std::string*> replacements[] = {
		{ "%NAME%", &options.name },
		{ "%SIGNATURE%", &signature },
		{ "%IDENTIFIER%", &identifier },
		{ "%GUARD%", &guard }
	};

	std::string result = text;
	for (const auto& [placeholder, value] : replacements) {
		size_t length = strlen(placeholder);
		size_t position = 0;
		while ((position = result.find(placeholder, position))
				!= std::string::npos) {
			result.replace(position, length, *value);
			position += value->size();
		}
	}
	return result;
}


static bool
IsDirectory(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0 && S_ISDIR(status.st_mode);
}


static bool
WriteTextFile(const std::string& path, const std::string& text,
	std::string& error)
{
	FILE* file = fopen(path.c_str(), "wb");
	if (file == nullptr) {
		error = "cannot create '" + path + "': " + strerror(errno);
		return false;
	}

	bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
	int writeError = errno;
	if (fclose(file) != 0 && written) {
		written = false;
		writeError = errno;
	}
	if (!written) {
		error = "cannot write '" + path + "': " + strerror(writeError);
		return false;
	}
	return true;
}


static Project
MakeProject(TemplateKind kind, const TemplateOptions& options,
	const std::string& signature, std::vector<TemplateFile>& files)
{
	const std::string& name = options.name;

	Project project;
	project.name = name;

	Configuration debug;
	debug.name = "Debug";
	debug.settings["OPTIMIZE"] = "0";
	debug.settings["DEBUG"] = "1";
	Configuration release;
	release.name = "Release";
	release.settings["OPTIMIZE"] = "2";
	release.settings["DEBUG"] = "0";
	project.configurations = { debug, release };

	Target target;
	target.name = name;
	target.includePaths = { "src" };
	target.settings["CXXFLAGS"] = "-Wall";

	Group sources;
	sources.name = "Sources";

	switch (kind) {
		case TemplateKind::Application:
		{
			target.type = TargetType::Application;
			target.signature = signature;
			target.sources = { "src/main.cpp" };
			target.resources = { name + ".rdef" };
			target.libraries = { "be" };
			files.push_back({ "src/main.cpp", kApplicationMain });
			files.push_back({ name + ".rdef", kApplicationResources });

			Group resources;
			resources.name = "Resources";
			resources.files = target.resources;
			sources.files = target.sources;
			project.rootGroup.groups = { sources, resources };
			break;
		}

		case TemplateKind::CommandLineTool:
			target.type = TargetType::CommandLineTool;
			target.sources = { "src/main.cpp" };
			files.push_back({ "src/main.cpp", kToolMain });
			sources.files = target.sources;
			project.rootGroup.groups = { sources };
			break;

		case TemplateKind::SharedLibrary:
		case TemplateKind::StaticLibrary:
			target.type = kind == TemplateKind::SharedLibrary
				? TargetType::SharedLibrary : TargetType::StaticLibrary;
			target.sources = { "src/" + name + ".cpp" };
			target.headers = { "src/" + name + ".h" };
			files.push_back({ "src/" + name + ".h", kLibraryHeader });
			files.push_back({ "src/" + name + ".cpp", kLibrarySource });
			sources.files = { target.headers[0], target.sources[0] };
			project.rootGroup.groups = { sources };
			break;
	}
	project.targets = { target };

	Scheme scheme;
	scheme.name = name;
	scheme.targetName = name;
	scheme.configurationName = "Debug";
	project.schemes = { scheme };
	return project;
}


// Removes what CreateProjectFromTemplate() created after a failure.
static void
RemoveCreated(const std::vector<std::string>& paths)
{
	for (std::vector<std::string>::const_reverse_iterator path
			= paths.rbegin(); path != paths.rend(); path++) {
		if (IsDirectory(*path))
			rmdir(path->c_str());
		else
			unlink(path->c_str());
	}
}


const char*
TemplateKindName(TemplateKind kind)
{
	switch (kind) {
		case TemplateKind::Application:
			return "Haiku Application";
		case TemplateKind::CommandLineTool:
			return "Command-Line Tool";
		case TemplateKind::SharedLibrary:
			return "Shared Library";
		case TemplateKind::StaticLibrary:
			return "Static Library";
	}
	return "";
}


bool
CreateProjectFromTemplate(TemplateKind kind, const TemplateOptions& options,
	std::string& projectFilePath, std::string& error)
{
	if (!IsValidName(options.name)) {
		error = "'" + options.name + "' is not a valid project name; use a "
			"letter followed by letters, digits, '_' or '-'";
		return false;
	}
	if (options.directory.empty() || options.directory[0] != '/') {
		error = "the parent directory must be an absolute path";
		return false;
	}
	if (!IsDirectory(options.directory)) {
		error = "the directory '" + options.directory + "' does not exist";
		return false;
	}

	std::string projectDirectory = options.directory
		+ (options.directory.back() == '/' ? "" : "/") + options.name;
	if (mkdir(projectDirectory.c_str(), 0755) != 0) {
		error = errno == EEXIST
			? "'" + projectDirectory + "' already exists"
			: "cannot create '" + projectDirectory + "': " + strerror(errno);
		return false;
	}

	std::vector<std::string> created = { projectDirectory };
	std::string sourceDirectory = projectDirectory + "/src";
	if (mkdir(sourceDirectory.c_str(), 0755) != 0) {
		error = "cannot create '" + sourceDirectory + "': " + strerror(errno);
		RemoveCreated(created);
		return false;
	}
	created.push_back(sourceDirectory);

	std::string signature = options.signature.empty()
		? "application/x-vnd." + options.name : options.signature;
	std::vector<TemplateFile> files;
	Project project = MakeProject(kind, options, signature, files);

	for (const TemplateFile& file : files) {
		std::string path = projectDirectory + "/" + file.path;
		if (!WriteTextFile(path, Substitute(file.text, options, signature),
				error)) {
			RemoveCreated(created);
			return false;
		}
		created.push_back(path);
	}

	std::string path = projectDirectory + "/" + options.name + ".hcproj";
	if (!ProjectFile::Save(project, path, error)) {
		RemoveCreated(created);
		return false;
	}

	projectFilePath = path;
	return true;
}


} // namespace HaikuCode
