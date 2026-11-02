/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include <string>
#include <sys/stat.h>
#include <vector>

#include "BuildPlanner.h"
#include "MakefileGenerator.h"
#include "ProcessRunner.h"
#include "ProjectFile.h"
#include "ProjectTemplates.h"
#include "TestHarness.h"
#include "TestUtilities.h"


using namespace HaikuCode;
using namespace HaikuCodeTest;


static bool
Exists(const std::string& path)
{
	struct stat status;
	return stat(path.c_str(), &status) == 0;
}


static int
Run(const Command& command, std::string& output)
{
	ProcessRunner runner;
	std::string error;
	if (!runner.Start(command, error)) {
		output = error;
		return -1;
	}
	return runner.Wait([&output](const std::string& line) {
		output += line + "\n";
	});
}


static void
CollectGroupFiles(const Group& group, std::vector<std::string>& files)
{
	files.insert(files.end(), group.files.begin(), group.files.end());
	for (const Group& child : group.groups)
		CollectGroupFiles(child, files);
}


// Creates a project of the given kind and checks that it loads, validates,
// lists only existing files and prepares a Makefile that make accepts.
static Project
CreateAndCheck(TemplateKind kind, TargetType type, const std::string& name,
	std::string& projectDirectory)
{
	TemplateOptions options;
	options.name = name;
	options.directory = FreshDirectory("Templates-" + name);
	EXPECT_FALSE(options.directory.empty());
	projectDirectory = options.directory + "/" + name;

	std::string path;
	std::string error;
	EXPECT_TRUE(CreateProjectFromTemplate(kind, options, path, error));
	EXPECT_EQ(error, "");
	EXPECT_EQ(path, projectDirectory + "/" + name + ".hcproj");

	Project project;
	EXPECT_TRUE(ProjectFile::Load(path, project, error));
	EXPECT_EQ(ProjectFile::Serialize(project), ReadTextFile(path));
	EXPECT_EQ(project.name, name);

	const Target* target = project.FindTarget(name);
	EXPECT_TRUE(target != nullptr);
	if (target == nullptr)
		return project;
	EXPECT_TRUE(target->type == type);
	EXPECT_TRUE(MakefileGenerator::Validate(*target, error));

	std::vector<std::string> files = target->sources;
	files.insert(files.end(), target->headers.begin(), target->headers.end());
	files.insert(files.end(), target->resources.begin(),
		target->resources.end());
	CollectGroupFiles(project.rootGroup, files);
	EXPECT_FALSE(files.empty());
	for (const std::string& file : files) {
		EXPECT_TRUE(Exists(projectDirectory + "/" + file));
		EXPECT_TRUE(Contains(ReadTextFile(projectDirectory + "/" + file),
			"Created by HaikuCode."));
	}

	EXPECT_EQ(project.schemes.size(), 1u);
	if (project.schemes.size() != 1)
		return project;
	BuildPlanner planner;
	EXPECT_TRUE(planner.Prepare(project, project.schemes[0], error));

	Command dryRun = planner.MakeCommand(project, project.schemes[0],
		BuildAction::Build);
	dryRun.arguments = { "make", "-n", "-f", "Makefile", "all" };
	std::string output;
	EXPECT_EQ(Run(dryRun, output), 0);
	EXPECT_TRUE(Contains(output, target->ProductName()));
	return project;
}


TEST(ProjectTemplatesKindNames)
{
	EXPECT_STREQ(TemplateKindName(TemplateKind::Application),
		"Haiku Application");
	EXPECT_STREQ(TemplateKindName(TemplateKind::CommandLineTool),
		"Command-Line Tool");
	EXPECT_STREQ(TemplateKindName(TemplateKind::SharedLibrary),
		"Shared Library");
	EXPECT_STREQ(TemplateKindName(TemplateKind::StaticLibrary),
		"Static Library");
}


TEST(ProjectTemplatesApplication)
{
	std::string directory;
	Project project = CreateAndCheck(TemplateKind::Application,
		TargetType::Application, "App", directory);

	const Target* target = project.FindTarget("App");
	EXPECT_TRUE(target != nullptr);
	if (target != nullptr) {
		EXPECT_EQ(target->signature, "application/x-vnd.App");
		EXPECT_TRUE(target->sources
			== std::vector<std::string>{ "src/main.cpp" });
		EXPECT_TRUE(target->resources
			== std::vector<std::string>{ "App.rdef" });
		EXPECT_TRUE(target->libraries == std::vector<std::string>{ "be" });
		EXPECT_EQ(target->settings.at("CXXFLAGS"), "-Wall");
	}
	EXPECT_EQ(project.rootGroup.groups.size(), 2u);

	std::string main = ReadTextFile(directory + "/src/main.cpp");
	EXPECT_TRUE(Contains(main, "\"application/x-vnd.App\""));
	EXPECT_TRUE(Contains(main, "\"Hello from App!\""));
	EXPECT_TRUE(Contains(main, "B_QUIT_ON_WINDOW_CLOSE"));
	std::string resources = ReadTextFile(directory + "/App.rdef");
	EXPECT_TRUE(Contains(resources,
		"resource app_signature \"application/x-vnd.App\";"));
	EXPECT_TRUE(Contains(resources, "B_APPV_DEVELOPMENT"));
	EXPECT_TRUE(Contains(resources, "resource app_flags B_SINGLE_LAUNCH;"));
	EXPECT_FALSE(Contains(main + resources, "%"));
}


TEST(ProjectTemplatesCustomSignature)
{
	TemplateOptions options;
	options.name = "Custom";
	options.directory = FreshDirectory("Templates-Custom");
	options.signature = "application/x-vnd.Example-Custom";
	std::string path;
	std::string error;
	EXPECT_TRUE(CreateProjectFromTemplate(TemplateKind::Application, options,
		path, error));

	Project project;
	EXPECT_TRUE(ProjectFile::Load(path, project, error));
	EXPECT_EQ(project.targets.size(), 1u);
	if (project.targets.size() == 1) {
		EXPECT_EQ(project.targets[0].signature,
			"application/x-vnd.Example-Custom");
	}
	std::string directory = options.directory + "/Custom";
	EXPECT_TRUE(Contains(ReadTextFile(directory + "/src/main.cpp"),
		"\"application/x-vnd.Example-Custom\""));
	EXPECT_TRUE(Contains(ReadTextFile(directory + "/Custom.rdef"),
		"\"application/x-vnd.Example-Custom\""));
}


TEST(ProjectTemplatesCommandLineToolBuildsAndRuns)
{
	std::string directory;
	Project project = CreateAndCheck(TemplateKind::CommandLineTool,
		TargetType::CommandLineTool, "Tool", directory);
	EXPECT_TRUE(Contains(ReadTextFile(directory + "/src/main.cpp"),
		"printf(\"Hello from Tool!\\n\");"));
	if (project.targets.empty() || project.schemes.empty())
		return;

	// Tools need no Haiku headers, so this one really builds here.
	BuildPlanner planner;
	std::string output;
	EXPECT_EQ(Run(planner.MakeCommand(project, project.schemes[0],
		BuildAction::Build), output), 0);
	output.clear();
	EXPECT_EQ(Run(planner.RunCommand(project, project.schemes[0]), output),
		0);
	EXPECT_EQ(output, "Hello from Tool!\n");
}


TEST(ProjectTemplatesLibraries)
{
	std::string directory;
	Project shared = CreateAndCheck(TemplateKind::SharedLibrary,
		TargetType::SharedLibrary, "Shared-Kit", directory);
	std::string header = ReadTextFile(directory + "/src/Shared-Kit.h");
	EXPECT_TRUE(Contains(header, "#ifndef SHARED_KIT_H\n"));
	EXPECT_TRUE(Contains(header, "extern \"C\" {"));
	EXPECT_TRUE(Contains(header, "int Shared_Kit_version();"));
	std::string source = ReadTextFile(directory + "/src/Shared-Kit.cpp");
	EXPECT_TRUE(Contains(source, "#include \"Shared-Kit.h\""));
	EXPECT_TRUE(Contains(source, "Shared_Kit_version()\n{\n\treturn 1;"));
	if (!shared.targets.empty()) {
		EXPECT_TRUE(shared.targets[0].headers
			== std::vector<std::string>{ "src/Shared-Kit.h" });
	}

	Project archive = CreateAndCheck(TemplateKind::StaticLibrary,
		TargetType::StaticLibrary, "Archive", directory);
	if (archive.targets.empty() || archive.schemes.empty())
		return;

	BuildPlanner planner;
	std::string output;
	EXPECT_EQ(Run(planner.MakeCommand(archive, archive.schemes[0],
		BuildAction::Build), output), 0);
	EXPECT_TRUE(Exists(BuildPlanner::ProductPath(archive, archive.targets[0],
		archive.configurations[0])));
}


TEST(ProjectTemplatesRejectsBadInput)
{
	std::string parent = FreshDirectory("Templates-Rejects");
	TemplateOptions options;
	options.name = "Twice";
	options.directory = parent;
	std::string path;
	std::string error;
	EXPECT_TRUE(CreateProjectFromTemplate(TemplateKind::CommandLineTool,
		options, path, error));
	EXPECT_FALSE(CreateProjectFromTemplate(TemplateKind::CommandLineTool,
		options, path, error));
	EXPECT_TRUE(Contains(error, "already exists"));

	const char* invalidNames[] = { "", "1App", "My App", "a/b", "-x",
		"_x", "caf\xc3\xa9", "..", "a.b" };
	for (const char* name : invalidNames) {
		options.name = name;
		error.clear();
		EXPECT_FALSE(CreateProjectFromTemplate(TemplateKind::Application,
			options, path, error));
		EXPECT_FALSE(error.empty());
		if (*name != '\0' && std::string(name) != "..")
			EXPECT_FALSE(Exists(parent + "/" + name));
	}

	options.name = "Valid";
	options.directory = parent + "/missing";
	EXPECT_FALSE(CreateProjectFromTemplate(TemplateKind::Application,
		options, path, error));
	options.directory = "relative/path";
	EXPECT_FALSE(CreateProjectFromTemplate(TemplateKind::Application,
		options, path, error));
	EXPECT_FALSE(Exists(parent + "/Valid"));
}
