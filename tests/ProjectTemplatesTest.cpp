/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "ProjectTemplatesTest.h"

#include <string>
#include <sys/stat.h>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "BuildPlanner.h"
#include "MakefileGenerator.h"
#include "ProcessRunner.h"
#include "ProjectFile.h"
#include "ProjectTemplates.h"
#include "TestPrinters.h"
#include "TestUtilities.h"


using namespace HiLo;
using namespace HiLoTest;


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
	CPPUNIT_ASSERT(!options.directory.empty());
	projectDirectory = options.directory + "/" + name;

	std::string path;
	std::string error;
	CPPUNIT_ASSERT(CreateProjectFromTemplate(kind, options, path, error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);
	CPPUNIT_ASSERT_EQUAL(path, projectDirectory + "/" + name + ".hiloproj");

	Project project;
	CPPUNIT_ASSERT(ProjectFile::Load(path, project, error));
	CPPUNIT_ASSERT_EQUAL(ProjectFile::Serialize(project), ReadTextFile(path));
	CPPUNIT_ASSERT_EQUAL(project.name, name);

	const Target* target = project.FindTarget(name);
	CPPUNIT_ASSERT(target != nullptr);
	CPPUNIT_ASSERT(target->type == type);
	CPPUNIT_ASSERT(MakefileGenerator::Validate(*target, error));

	std::vector<std::string> files = target->sources;
	files.insert(files.end(), target->headers.begin(), target->headers.end());
	files.insert(files.end(), target->resources.begin(),
		target->resources.end());
	CollectGroupFiles(project.rootGroup, files);
	CPPUNIT_ASSERT(!files.empty());
	for (const std::string& file : files) {
		CPPUNIT_ASSERT(Exists(projectDirectory + "/" + file));
		CPPUNIT_ASSERT(Contains(ReadTextFile(projectDirectory + "/" + file),
			"Created by HiLo Developer Studio."));
	}

	CPPUNIT_ASSERT_EQUAL(size_t(1), project.schemes.size());
	BuildPlanner planner;
	CPPUNIT_ASSERT(planner.Prepare(project, project.schemes[0],
		SchemeAction::Build, error));

	Command dryRun = planner.MakeCommand(project, project.schemes[0],
		SchemeAction::Build, BuildAction::Build);
	dryRun.arguments = { "make", "-n", "-f", "Makefile", "all" };
	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, Run(dryRun, output));
	CPPUNIT_ASSERT(Contains(output, target->ProductName()));
	return project;
}


ProjectTemplatesTest::ProjectTemplatesTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
ProjectTemplatesTest::TestKindNames()
{
	CPPUNIT_ASSERT_EQUAL(std::string("Haiku Application"),
		std::string(TemplateKindName(TemplateKind::Application)));
	CPPUNIT_ASSERT_EQUAL(std::string("Command-Line Tool"),
		std::string(TemplateKindName(TemplateKind::CommandLineTool)));
	CPPUNIT_ASSERT_EQUAL(std::string("Shared Library"),
		std::string(TemplateKindName(TemplateKind::SharedLibrary)));
	CPPUNIT_ASSERT_EQUAL(std::string("Static Library"),
		std::string(TemplateKindName(TemplateKind::StaticLibrary)));
}


void
ProjectTemplatesTest::TestApplication()
{
	std::string directory;
	Project project = CreateAndCheck(TemplateKind::Application,
		TargetType::Application, "App", directory);

	const Target* target = project.FindTarget("App");
	CPPUNIT_ASSERT(target != nullptr);
	CPPUNIT_ASSERT_EQUAL(std::string("application/x-vnd.App"),
		target->signature);
	CPPUNIT_ASSERT(target->sources
		== std::vector<std::string>{ "src/main.cpp" });
	CPPUNIT_ASSERT(target->resources == std::vector<std::string>{ "App.rdef" });
	CPPUNIT_ASSERT(target->libraries == std::vector<std::string>{ "be" });
	CPPUNIT_ASSERT_EQUAL(std::string("-Wall"), target->settings.at("CXXFLAGS"));
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.rootGroup.groups.size());

	std::string main = ReadTextFile(directory + "/src/main.cpp");
	CPPUNIT_ASSERT(Contains(main, "\"application/x-vnd.App\""));
	CPPUNIT_ASSERT(Contains(main, "\"Hello from App!\""));
	CPPUNIT_ASSERT(Contains(main, "B_QUIT_ON_WINDOW_CLOSE"));
	std::string resources = ReadTextFile(directory + "/App.rdef");
	CPPUNIT_ASSERT(Contains(resources,
		"resource app_signature \"application/x-vnd.App\";"));
	CPPUNIT_ASSERT(Contains(resources, "B_APPV_DEVELOPMENT"));
	CPPUNIT_ASSERT(Contains(resources, "resource app_flags B_SINGLE_LAUNCH;"));
	CPPUNIT_ASSERT(!Contains(main + resources, "%"));
}


void
ProjectTemplatesTest::TestCustomSignature()
{
	TemplateOptions options;
	options.name = "Custom";
	options.directory = FreshDirectory("Templates-Custom");
	options.signature = "application/x-vnd.Example-Custom";
	std::string path;
	std::string error;
	CPPUNIT_ASSERT(CreateProjectFromTemplate(TemplateKind::Application, options,
		path, error));

	Project project;
	CPPUNIT_ASSERT(ProjectFile::Load(path, project, error));
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.targets.size());
	CPPUNIT_ASSERT_EQUAL(std::string("application/x-vnd.Example-Custom"),
		project.targets[0].signature);
	std::string directory = options.directory + "/Custom";
	CPPUNIT_ASSERT(Contains(ReadTextFile(directory + "/src/main.cpp"),
		"\"application/x-vnd.Example-Custom\""));
	CPPUNIT_ASSERT(Contains(ReadTextFile(directory + "/Custom.rdef"),
		"\"application/x-vnd.Example-Custom\""));
}


void
ProjectTemplatesTest::TestCommandLineToolBuildsAndRuns()
{
	std::string directory;
	Project project = CreateAndCheck(TemplateKind::CommandLineTool,
		TargetType::CommandLineTool, "Tool", directory);
	CPPUNIT_ASSERT(Contains(ReadTextFile(directory + "/src/main.cpp"),
		"printf(\"Hello from Tool!\\n\");"));

	// Tools need no Haiku headers, so this one really builds here.
	BuildPlanner planner;
	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, Run(planner.MakeCommand(project, project.schemes[0],
		SchemeAction::Run, BuildAction::Build), output));
	output.clear();
	CPPUNIT_ASSERT_EQUAL(0,
		Run(planner.RunCommand(project, project.schemes[0]), output));
	CPPUNIT_ASSERT_EQUAL(std::string("Hello from Tool!\n"), output);
}


void
ProjectTemplatesTest::TestLibraries()
{
	std::string directory;
	Project shared = CreateAndCheck(TemplateKind::SharedLibrary,
		TargetType::SharedLibrary, "Shared-Kit", directory);
	std::string header = ReadTextFile(directory + "/src/Shared-Kit.h");
	CPPUNIT_ASSERT(Contains(header, "#ifndef SHARED_KIT_H\n"));
	CPPUNIT_ASSERT(Contains(header, "extern \"C\" {"));
	CPPUNIT_ASSERT(Contains(header, "int Shared_Kit_version();"));
	std::string source = ReadTextFile(directory + "/src/Shared-Kit.cpp");
	CPPUNIT_ASSERT(Contains(source, "#include \"Shared-Kit.h\""));
	CPPUNIT_ASSERT(Contains(source, "Shared_Kit_version()\n{\n\treturn 1;"));
	CPPUNIT_ASSERT(shared.targets[0].headers
		== std::vector<std::string>{ "src/Shared-Kit.h" });

	Project archive = CreateAndCheck(TemplateKind::StaticLibrary,
		TargetType::StaticLibrary, "Archive", directory);

	BuildPlanner planner;
	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, Run(planner.MakeCommand(archive, archive.schemes[0],
		SchemeAction::Build, BuildAction::Build), output));
	CPPUNIT_ASSERT(Exists(BuildPlanner::ProductPath(archive, archive.targets[0],
		archive.configurations[0])));
}


void
ProjectTemplatesTest::TestRejectsBadInput()
{
	std::string parent = FreshDirectory("Templates-Rejects");
	TemplateOptions options;
	options.name = "Twice";
	options.directory = parent;
	std::string path;
	std::string error;
	CPPUNIT_ASSERT(CreateProjectFromTemplate(TemplateKind::CommandLineTool,
		options, path, error));
	CPPUNIT_ASSERT(!CreateProjectFromTemplate(TemplateKind::CommandLineTool,
		options, path, error));
	CPPUNIT_ASSERT(Contains(error, "already exists"));

	const char* invalidNames[] = { "", "1App", "My App", "a/b", "-x",
		"_x", "caf\xc3\xa9", "..", "a.b" };
	for (const char* name : invalidNames) {
		options.name = name;
		error.clear();
		CPPUNIT_ASSERT(!CreateProjectFromTemplate(TemplateKind::Application,
			options, path, error));
		CPPUNIT_ASSERT(!error.empty());
		if (*name != '\0' && std::string(name) != "..")
			CPPUNIT_ASSERT(!Exists(parent + "/" + name));
	}

	options.name = "Valid";
	options.directory = parent + "/missing";
	CPPUNIT_ASSERT(!CreateProjectFromTemplate(TemplateKind::Application,
		options, path, error));
	options.directory = "relative/path";
	CPPUNIT_ASSERT(!CreateProjectFromTemplate(TemplateKind::Application,
		options, path, error));
	CPPUNIT_ASSERT(!Exists(parent + "/Valid"));
}


// The generated sources need CppUnit, which is not installed on the host,
// so this checks the project edits, the files and the Makefile with "make
// -n" but compiles nothing.
void
ProjectTemplatesTest::TestUnitTestTarget()
{
	std::string directory;
	Project project = CreateAndCheck(TemplateKind::CommandLineTool,
		TargetType::CommandLineTool, "Tested", directory);
	CPPUNIT_ASSERT_EQUAL(project.directory, directory);

	std::string error;
	CPPUNIT_ASSERT(CreateUnitTestTarget(project, "Tested-Unit", error));
	CPPUNIT_ASSERT_EQUAL(std::string(""), error);

	const std::string prefix = "tests/Tested-Unit/";
	const Target* target = project.FindTarget("Tested-Unit");
	CPPUNIT_ASSERT(target != nullptr);
	CPPUNIT_ASSERT_EQUAL(TargetType::UnitTest, target->type);
	CPPUNIT_ASSERT(target->sources == (std::vector<std::string>{
		prefix + "Tested-UnitTest.cpp", prefix + "TestRunner.cpp" }));
	CPPUNIT_ASSERT(target->headers == (std::vector<std::string>{
		prefix + "Tested-UnitTest.h" }));
	CPPUNIT_ASSERT(target->libraries == std::vector<std::string>{ "cppunit" });
	CPPUNIT_ASSERT(target->includePaths.empty());
	CPPUNIT_ASSERT(target->resources.empty());
	CPPUNIT_ASSERT(MakefileGenerator::Validate(*target, error));
	CPPUNIT_ASSERT_EQUAL(size_t(2), project.targets.size());
	CPPUNIT_ASSERT_EQUAL(size_t(1), project.schemes.size());

	CPPUNIT_ASSERT_EQUAL(size_t(2), project.rootGroup.groups.size());
	const Group& tests = project.rootGroup.groups[1];
	CPPUNIT_ASSERT_EQUAL(std::string("Tests"), tests.name);
	CPPUNIT_ASSERT(tests.files == (std::vector<std::string>{
		prefix + "Tested-UnitTest.h", prefix + "Tested-UnitTest.cpp",
		prefix + "TestRunner.cpp" }));

	std::string header = ReadTextFile(directory + "/" + prefix
		+ "Tested-UnitTest.h");
	CPPUNIT_ASSERT(Contains(header, "#ifndef TESTED_UNIT_TEST_H\n"));
	CPPUNIT_ASSERT(Contains(header,
		"class Tested_UnitTest : public CppUnit::TestCase {"));
	CPPUNIT_ASSERT(Contains(header,
		"Tested_UnitTest(std::string name = \"\");"));
	CPPUNIT_ASSERT(Contains(header, "static\tCppUnit::Test*\t\tsuite();"));
	CPPUNIT_ASSERT(Contains(header, "CppUnit::Test* addonTestFunc();"));
	std::string source = ReadTextFile(directory + "/" + prefix
		+ "Tested-UnitTest.cpp");
	CPPUNIT_ASSERT(Contains(source, "#include \"Tested-UnitTest.h\""));
	CPPUNIT_ASSERT(Contains(source, "CPPUNIT_ASSERT_EQUAL(4, 2 + 2);"));
	CPPUNIT_ASSERT(Contains(source,
		"new CppUnit::TestSuite(\"Tested_UnitTest\");"));
	CPPUNIT_ASSERT(Contains(source,
		"new CppUnit::TestCaller<Tested_UnitTest>(\"Example\",\n"
		"\t\t&Tested_UnitTest::TestExample)"));
	CPPUNIT_ASSERT(Contains(source, "addonTestFunc()\n{\n"
		"\tCppUnit::TestSuite* suite = new CppUnit::TestSuite("
		"\"Tested-Unit\");\n"));
	std::string runner = ReadTextFile(directory + "/" + prefix
		+ "TestRunner.cpp");
	CPPUNIT_ASSERT(Contains(runner,
		"Generated by HiLo Developer Studio. Runs the CppUnit tests of this "
		"target."));
	CPPUNIT_ASSERT(Contains(runner, "extern CppUnit::Test* addonTestFunc();"));
	CPPUNIT_ASSERT(Contains(runner, "\"--list\""));
	CPPUNIT_ASSERT(Contains(runner, "\"No such test: \""));
	CPPUNIT_ASSERT(Contains(runner, "#include <cppunit/TestListener.h>\n"));
	CPPUNIT_ASSERT(!Contains(header + source + runner, "%"));

	// A second call with the same name changes nothing.
	Project before = project;
	CPPUNIT_ASSERT(!CreateUnitTestTarget(project, "Tested-Unit", error));
	CPPUNIT_ASSERT(Contains(error, "already exists"));
	CPPUNIT_ASSERT(project == before);

	// Existing files block the target too, and so does a bad name.
	Project other = before;
	other.targets.pop_back();
	error.clear();
	CPPUNIT_ASSERT(!CreateUnitTestTarget(other, "Tested-Unit", error));
	CPPUNIT_ASSERT(Contains(error, "Tested-UnitTest.h' already exists"));
	CPPUNIT_ASSERT_EQUAL(size_t(1), other.targets.size());
	error.clear();
	CPPUNIT_ASSERT(!CreateUnitTestTarget(other, "Bad Name", error));
	CPPUNIT_ASSERT(!error.empty());
	CPPUNIT_ASSERT(!Exists(directory + "/tests/Bad Name"));

	std::string path = directory + "/Tested.hiloproj";
	CPPUNIT_ASSERT(ProjectFile::Save(project, path, error));
	Project loaded;
	CPPUNIT_ASSERT(ProjectFile::Load(path, loaded, error));
	CPPUNIT_ASSERT(loaded == project);
	CPPUNIT_ASSERT_EQUAL(ProjectFile::Serialize(loaded), ReadTextFile(path));
	CPPUNIT_ASSERT(Contains(ReadTextFile(path), "\ttype unit-test\n"));

	Scheme scheme;
	scheme.name = "Tested-Unit";
	scheme.targetName = "Tested-Unit";
	scheme.configurationName = "Debug";
	BuildPlanner planner;
	CPPUNIT_ASSERT(planner.Prepare(project, scheme, SchemeAction::Test, error));
	Command dryRun = planner.MakeCommand(project, scheme, SchemeAction::Test,
		BuildAction::Build);
	dryRun.arguments = { "make", "-n", "-f", "Makefile", "all" };
	std::string output;
	CPPUNIT_ASSERT_EQUAL(0, Run(dryRun, output));
	CPPUNIT_ASSERT(Contains(output, "TestRunner.cpp"));
	CPPUNIT_ASSERT(Contains(output, "-o Tested-Unit "));
	CPPUNIT_ASSERT(Contains(output, "-lcppunit"));
	Command run = planner.RunCommand(project, scheme);
	CPPUNIT_ASSERT_EQUAL(size_t(1), run.arguments.size());
	CPPUNIT_ASSERT_EQUAL(run.arguments[0],
		directory + "/build/Tested-Unit-Debug/Tested-Unit");
}


CppUnit::Test*
ProjectTemplatesTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("ProjectTemplatesTest");
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>("KindNames",
		&ProjectTemplatesTest::TestKindNames));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>("Application",
		&ProjectTemplatesTest::TestApplication));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>(
		"CustomSignature", &ProjectTemplatesTest::TestCustomSignature));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>(
		"CommandLineToolBuildsAndRuns",
		&ProjectTemplatesTest::TestCommandLineToolBuildsAndRuns));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>("Libraries",
		&ProjectTemplatesTest::TestLibraries));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>(
		"RejectsBadInput", &ProjectTemplatesTest::TestRejectsBadInput));
	suite->addTest(new CppUnit::TestCaller<ProjectTemplatesTest>(
		"UnitTestTarget", &ProjectTemplatesTest::TestUnitTestTarget));
	return suite;
}
