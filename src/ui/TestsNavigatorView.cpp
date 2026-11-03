/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "TestsNavigatorView.h"

#include <Button.h>
#include <Catalog.h>
#include <ControlLook.h>
#include <Entry.h>
#include <Font.h>
#include <InterfaceDefs.h>
#include <LayoutBuilder.h>
#include <OutlineListView.h>
#include <ScrollView.h>
#include <StringItem.h>
#include <StringView.h>
#include <Window.h>
#include <algorithm>
#include <math.h>
#include <new>
#include <string.h>

#include "BuildRunner.h"
#include "Messages.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "TestsNavigatorView"


using HaikuCode::TestFailure;
using HaikuCode::TestOutcome;
using HaikuCode::TestStatus;


enum {
	kMsgTestsRun				= 'tsRn',
	kMsgTestItemInvoked			= 'tsIv',
	kMsgTestsOutput				= 'tsOu',
		// string "line"
	kMsgTestsProcessFinished	= 'tsPF'
		// int32 "exit_code"
};


// ProcessRunner's exit code when the program cannot be executed.
static const int32 kExitNotExecutable = 127;


// An item of the Tests navigator: a target, a suite, a test or one failure
// of a test. All but failures draw a status mark before the label.
class TestListItem : public BStringItem {
public:
			enum Kind {
				kTargetKind,
				kSuiteKind,
				kTestKind,
				kFailureKind
			};

								TestListItem(Kind kind, const char* label,
									uint32 level, const char* target,
									const char* name);

			Kind				ItemKind() const;
			const char*			Target() const;
			const char*			Name() const;
									// A test's full name, a suite's path,
									// empty for a target and a failure.
			TestStatus			Status() const;
			void				SetStatus(TestStatus status);

			void				SetLocation(const char* path, int32 line);
			const char*			Path() const;
									// Absolute; empty when unknown.
			int32				Line() const;

	virtual	void				DrawItem(BView* owner, BRect frame,
									bool complete = false);
	virtual	void				Update(BView* owner, const BFont* font);

private:
			void				_DrawMark(BView* owner, BRect rect) const;

			Kind				fKind;
			BString				fTarget;
			BString				fName;
			TestStatus			fStatus;
			BString				fPath;
			int32				fLine;
};


// The side of a status mark: 8 pixels at the default 12 point font.
static float
MarkSize()
{
	return ceilf(be_plain_font->Size() * 2.0f / 3.0f);
}


TestListItem::TestListItem(Kind kind, const char* label, uint32 level,
	const char* target, const char* name)
	:
	BStringItem(label, level),
	fKind(kind),
	fTarget(target),
	fName(name),
	fStatus(TestStatus::NotRun),
	fLine(0)
{
}


TestListItem::Kind
TestListItem::ItemKind() const
{
	return fKind;
}


const char*
TestListItem::Target() const
{
	return fTarget.String();
}


const char*
TestListItem::Name() const
{
	return fName.String();
}


TestStatus
TestListItem::Status() const
{
	return fStatus;
}


void
TestListItem::SetStatus(TestStatus status)
{
	fStatus = status;
}


void
TestListItem::SetLocation(const char* path, int32 line)
{
	fPath = path;
	fLine = line;
}


const char*
TestListItem::Path() const
{
	return fPath.String();
}


int32
TestListItem::Line() const
{
	return fLine;
}


// As BStringItem::DrawItem(), with the mark between the left edge and the
// label; failures leave its place blank. BListView::DrawItem() has set the
// text colour.
void
TestListItem::DrawItem(BView* owner, BRect frame, bool complete)
{
	if (Text() == NULL)
		return;

	const rgb_color lowColor = owner->LowColor();
	const rgb_color highColor = owner->HighColor();
	if (IsSelected() || complete) {
		const rgb_color color = IsSelected()
			? ui_color(B_LIST_SELECTED_BACKGROUND_COLOR) : owner->ViewColor();
		owner->SetLowColor(color);
		owner->FillRect(frame, B_SOLID_LOW);
	} else
		owner->SetLowColor(owner->ViewColor());

	const float spacing = be_control_look->DefaultLabelSpacing();
	const float size = MarkSize();
	const float left = frame.left + spacing;
	if (fKind != kFailureKind) {
		const float top = floorf((frame.top + frame.bottom - size) / 2.0f);
		_DrawMark(owner, BRect(left, top, left + size - 1, top + size - 1));
		owner->SetHighColor(highColor);
	}

	owner->MovePenTo(left + size + spacing, frame.top + BaselineOffset());
	owner->DrawString(Text());

	owner->SetLowColor(lowColor);
}


// Leaves room for the mark before the label.
void
TestListItem::Update(BView* owner, const BFont* font)
{
	BStringItem::Update(owner, font);
	SetWidth(Width() + MarkSize() + be_control_look->DefaultLabelSpacing());
}


// A filled circle: green passed, red failed, amber running; a grey ring
// for not run.
void
TestListItem::_DrawMark(BView* owner, BRect rect) const
{
	static const rgb_color kPassed = { 46, 160, 67, 255 };
	static const rgb_color kFailed = { 218, 54, 51, 255 };
	static const rgb_color kRunning = { 240, 160, 32, 255 };
	static const rgb_color kNotRun = { 140, 140, 140, 255 };

	switch (fStatus) {
		case TestStatus::Passed:
			owner->SetHighColor(kPassed);
			owner->FillEllipse(rect);
			break;
		case TestStatus::Failed:
		case TestStatus::Error:
			owner->SetHighColor(kFailed);
			owner->FillEllipse(rect);
			break;
		case TestStatus::Running:
			owner->SetHighColor(kRunning);
			owner->FillEllipse(rect);
			break;
		case TestStatus::NotRun:
			owner->SetHighColor(kNotRun);
			owner->StrokeEllipse(rect);
			break;
	}
}


// Whether a test's full name is the given name or lies below it; an empty
// name matches every test.
static bool
MatchesName(const std::string& test, const std::string& name)
{
	if (name.empty() || test == name)
		return true;
	return test.size() > name.size()
		&& test.compare(0, name.size(), name) == 0
		&& test[name.size()] == '/';
}


static std::string
LeafName(const std::string& path)
{
	size_t slash = path.rfind('/');
	return slash == std::string::npos ? path : path.substr(slash + 1);
}


// "<file>:<line>: <message>" with the file's leaf name, or the message.
static BString
FailureLabel(const TestFailure& failure)
{
	if (failure.file.empty())
		return BString(failure.message.c_str());

	BString line;
	line << failure.line;
	BString label(B_TRANSLATE("%file%:%line%: %message%"));
	label.ReplaceFirst("%file%", LeafName(failure.file).c_str());
	label.ReplaceFirst("%line%", line);
	label.ReplaceFirst("%message%", failure.message.c_str());
	return label;
}


static BString
CountText(int32 count)
{
	BString text;
	text << count;
	return text;
}


// A suite or test in the tree built from the full names.
struct TestNode {
	std::string			label;
	std::string			name;
	bool				isTest = false;
	std::vector<TestNode> children;
};


static TestNode*
ChildNode(TestNode& parent, const std::string& label,
	const std::string& name, bool isTest)
{
	for (TestNode& child : parent.children) {
		if (child.label == label && child.isTest == isTest)
			return &child;
	}
	TestNode node;
	node.label = label;
	node.name = name;
	node.isTest = isTest;
	parent.children.push_back(node);
	return &parent.children.back();
}


TestsNavigatorView::TestsNavigatorView()
	:
	BGroupView("testsNavigator", B_VERTICAL, 0),
	fRunner(NULL),
	fHasProject(false),
	fJob(kJobNone),
	fJobForRun(false),
	fJobStopped(false),
	fGeneration(0),
	fJobGeneration(0),
	fRunActive(false),
	fRunListed(false),
	fRunStopped(false),
	fRunCount(0)
{
	fListView = new (std::nothrow) BOutlineListView("tests");
	// Fixed limits, so neither the items nor their absence size the pane.
	fListView->SetExplicitMinSize(BSize(160, 100));
	fListView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNLIMITED));
	fListView->SetInvocationMessage(
		new (std::nothrow) BMessage(kMsgTestItemInvoked));

	BScrollView* scrollView = new (std::nothrow) BScrollView("testsScroll",
		fListView, 0, false, true, B_NO_BORDER);

	fStatusView = new (std::nothrow) BStringView("testsStatus", "");
	// Neither the text width nor its maximum may size the navigator pane.
	fStatusView->SetTruncation(B_TRUNCATE_END);
	fStatusView->SetExplicitMinSize(BSize(50, B_SIZE_UNSET));
	fStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED, B_SIZE_UNSET));

	fRunButton = new (std::nothrow) BButton("runTests", B_TRANSLATE("Run"),
		new (std::nothrow) BMessage(kMsgTestsRun));

	BLayoutBuilder::Group<>(this)
		.Add(scrollView)
		.AddGroup(B_VERTICAL, B_USE_HALF_ITEM_SPACING)
			.SetInsets(B_USE_HALF_ITEM_INSETS)
			.Add(fStatusView)
			.AddGroup(B_HORIZONTAL, B_USE_HALF_ITEM_SPACING)
				.AddGlue()
				.Add(fRunButton)
			.End()
		.End();

	_UpdateStatus();
	_UpdateRunButton();
}


TestsNavigatorView::~TestsNavigatorView()
{
	// Waits for the runner thread; a runner still running is stopped.
	delete fRunner;
	_EmptyList();
}


void
TestsNavigatorView::AttachedToWindow()
{
	BGroupView::AttachedToWindow();
	fListView->SetTarget(this);
	fRunButton->SetTarget(this);

	// A messenger to a view needs the view's looper.
	if (fRunner == NULL) {
		fRunner = new (std::nothrow) BuildRunner(BMessenger(this));
		// A SetProject() or RunTests() before attachment.
		_StartNext();
	}
}


void
TestsNavigatorView::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgTestsRun:
			_RunSelection();
			break;

		case kMsgTestItemInvoked:
			_OpenItem();
			break;

		case kMsgTestsOutput:
		{
			const char* line;
			if (message->FindString("line", &line) == B_OK)
				_ProcessOutput(line);
			break;
		}

		case kMsgTestsProcessFinished:
			_ProcessFinished(message->GetInt32("exit_code", -1));
			break;

		default:
			BGroupView::MessageReceived(message);
			break;
	}
}


void
TestsNavigatorView::SetProject(const HaikuCode::Project& project)
{
	if (!fHasProject || project.directory != fDirectory) {
		// Another project: what runs is for the previous one.
		fGeneration++;
		if (fJob != kJobNone && fRunner != NULL) {
			fJobStopped = true;
			fRunner->Stop();
		}
		if (fRunActive) {
			fRunStopped = true;
			if (fJob == kJobNone)
				_EndRun(-1, false);
		}
		fTargets.clear();
		fPendingDiscoveries.clear();
		fRunSummary = "";
	}

	fHasProject = true;
	fDirectory = project.directory;

	std::vector<std::pair<std::string, ListState> > before;
	for (const TargetTests& target : fTargets)
		before.push_back(std::make_pair(target.name, target.state));

	// The targets found before keep their tests and outcomes.
	std::vector<TargetTests> targets;
	for (const HaikuCode::Target& target : project.targets) {
		if (target.type != HaikuCode::TargetType::UnitTest)
			continue;
		TargetTests* existing = _FindTarget(target.name);
		if (existing != NULL)
			targets.push_back(*existing);
		else {
			TargetTests tests;
			tests.name = target.name;
			targets.push_back(tests);
		}
	}
	fTargets = targets;

	for (TargetTests& target : fTargets) {
		if (target.state == kListed || target.state == kListFailed)
			continue;
		if (_ProductExists(target.name)) {
			target.state = kUnlisted;
			Discover(target.name.c_str());
		} else
			target.state = kNotBuilt;
	}

	// Saves call this often; the tree keeps what was collapsed unless the
	// targets changed.
	std::vector<std::pair<std::string, ListState> > after;
	for (const TargetTests& target : fTargets)
		after.push_back(std::make_pair(target.name, target.state));
	if (after != before || fListView->FullListCountItems() == 0)
		_RebuildTree();
	_UpdateStatus();
	_UpdateRunButton();
}


void
TestsNavigatorView::Clear()
{
	fGeneration++;
	if (fJob != kJobNone && fRunner != NULL) {
		fJobStopped = true;
		fRunner->Stop();
	}
	if (fRunActive) {
		// Ends when the process does; at once when there is none.
		fRunStopped = true;
		if (fJob == kJobNone)
			_EndRun(-1, false);
	}

	fHasProject = false;
	fDirectory.clear();
	fTargets.clear();
	fProductPaths.clear();
	fPendingDiscoveries.clear();
	fRunSummary = "";
	_RebuildTree();
	_UpdateStatus();
	_UpdateRunButton();
}


void
TestsNavigatorView::SetProductPath(const char* target,
	const char* productPath)
{
	if (target == NULL || productPath == NULL)
		return;
	fProductPaths[target] = productPath;
}


void
TestsNavigatorView::Discover(const char* target)
{
	if (!fHasProject || target == NULL || _FindTarget(target) == NULL)
		return;

	if (std::find(fPendingDiscoveries.begin(), fPendingDiscoveries.end(),
			target) == fPendingDiscoveries.end()) {
		fPendingDiscoveries.push_back(target);
	}
	_StartNext();
}


void
TestsNavigatorView::RunTests(const char* target, const char* name)
{
	const char* targetName = target != NULL ? target : "";
	if (fRunActive) {
		BString line(B_TRANSLATE("Tests are already running; the tests of "
			"%target% were not run."));
		line.ReplaceFirst("%target%", targetName);
		_Log(line.String());
		_PostFinished(targetName, -1, NULL);
		return;
	}
	if (!fHasProject || _FindTarget(targetName) == NULL) {
		BString line(B_TRANSLATE("There is no unit-test target named "
			"%target%."));
		line.ReplaceFirst("%target%", targetName);
		_Log(line.String());
		_PostFinished(targetName, -1, NULL);
		return;
	}
	if (Window() != NULL && fRunner == NULL) {
		_Log(B_TRANSLATE("Could not run the tests: out of memory."));
		_PostFinished(targetName, -1, NULL);
		return;
	}

	fRunActive = true;
	fRunListed = false;
	fRunStopped = false;
	fRunTarget = targetName;
	fRunName = name != NULL ? name : "";
	fRunCount = 0;
	fRunSummary = "";

	// The run lists the target itself.
	std::vector<std::string>::iterator pending = std::find(
		fPendingDiscoveries.begin(), fPendingDiscoveries.end(), fRunTarget);
	if (pending != fPendingDiscoveries.end())
		fPendingDiscoveries.erase(pending);

	// After a discovery that is running, if any.
	_StartNext();
	_UpdateStatus();
	_UpdateRunButton();
}


void
TestsNavigatorView::Stop()
{
	if (!fRunActive)
		return;

	fRunStopped = true;
	// A discovery the run waits for is left alone; the run ends after it.
	if (fRunner != NULL && (fJob == kJobRun
			|| (fJob == kJobList && fJobForRun))) {
		fJobStopped = true;
		fRunner->Stop();
	}
}


void
TestsNavigatorView::KillHard()
{
	if (fRunActive && fRunner != NULL && (fJob == kJobRun
			|| (fJob == kJobList && fJobForRun))) {
		fRunner->KillHard();
	}
}


bool
TestsNavigatorView::IsRunning() const
{
	return fJob != kJobNone || fRunActive;
}


TestsNavigatorView::TargetTests*
TestsNavigatorView::_FindTarget(const std::string& name)
{
	for (TargetTests& target : fTargets) {
		if (target.name == name)
			return &target;
	}
	return NULL;
}


std::string
TestsNavigatorView::_ProductPath(const std::string& target) const
{
	std::map<std::string, std::string>::const_iterator found
		= fProductPaths.find(target);
	return found != fProductPaths.end() ? found->second : std::string();
}


bool
TestsNavigatorView::_ProductExists(const std::string& target) const
{
	const std::string path = _ProductPath(target);
	return !path.empty() && BEntry(path.c_str()).Exists();
}


// Starts what waits, a run first: its "--list", then the run itself; then
// the discoveries. Nothing starts while a process runs or before the view
// is attached; _ProcessFinished() and AttachedToWindow() come back here.
void
TestsNavigatorView::_StartNext()
{
	if (fJob != kJobNone || fRunner == NULL)
		return;

	if (fRunActive) {
		// Both log why they cannot start.
		bool started = false;
		if (!fRunStopped && !fRunListed)
			started = _StartList(fRunTarget, true);
		else if (!fRunStopped)
			started = _StartTestRun();
		if (started)
			return;
		_EndRun(-1, false);
	}

	while (!fPendingDiscoveries.empty()) {
		const std::string target = fPendingDiscoveries.front();
		fPendingDiscoveries.erase(fPendingDiscoveries.begin());
		if (_StartList(target, false))
			return;
	}
	_UpdateStatus();
	_UpdateRunButton();
}


bool
TestsNavigatorView::_StartList(const std::string& target, bool forRun)
{
	TargetTests* tests = _FindTarget(target);
	if (tests == NULL)
		return false;

	const std::string productPath = _ProductPath(target);
	if (productPath.empty() || !BEntry(productPath.c_str()).Exists()) {
		if (tests->state != kListed)
			tests->state = kNotBuilt;
		if (forRun) {
			BString line(B_TRANSLATE("The test runner of %target% has not "
				"been built."));
			line.ReplaceFirst("%target%", target.c_str());
			_Log(line.String());
		}
		_RebuildTree();
		return false;
	}

	fOutput.clear();
	std::string error;
	status_t status = fRunner->Start(
		HaikuCode::TestListCommand(fDirectory, productPath),
		kMsgTestsProcessFinished, error, false, kMsgTestsOutput);
	if (status != B_OK) {
		if (error.empty())
			error = strerror(status);
		BString line(B_TRANSLATE("Could not list the tests of %target%: "
			"%error%"));
		line.ReplaceFirst("%target%", target.c_str());
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return false;
	}

	fJob = kJobList;
	fJobTarget = target;
	fJobForRun = forRun;
	fJobStopped = false;
	fJobGeneration = fGeneration;
	_UpdateStatus();
	return true;
}


// Runs the selected tests of the run's target, which "--list" has just
// listed, and marks them Running.
bool
TestsNavigatorView::_StartTestRun()
{
	TargetTests* tests = _FindTarget(fRunTarget);
	if (tests == NULL)
		return false;

	std::vector<std::string> expected;
	for (const std::string& test : tests->tests) {
		if (MatchesName(test, fRunName))
			expected.push_back(test);
	}
	std::vector<std::string> names;
	if (!fRunName.empty())
		names.push_back(fRunName);

	std::string error;
	status_t status = fRunner->Start(
		HaikuCode::TestRunCommand(fDirectory, _ProductPath(fRunTarget),
			names),
		kMsgTestsProcessFinished, error, false, kMsgTestsOutput);
	if (status != B_OK) {
		if (error.empty())
			error = strerror(status);
		BString line(B_TRANSLATE("Could not run the tests of %target%: "
			"%error%"));
		line.ReplaceFirst("%target%", fRunTarget.c_str());
		line.ReplaceFirst("%error%", error.c_str());
		_Log(line.String());
		return false;
	}

	fJob = kJobRun;
	fJobTarget = fRunTarget;
	fJobForRun = true;
	fJobStopped = false;
	fJobGeneration = fGeneration;
	fRunCount = (int32)expected.size();

	fParser.Reset();
	fParser.Expect(expected);
	fSeen.clear();
	for (const TestOutcome& outcome : fParser.Outcomes()) {
		fSeen.push_back(std::make_pair(outcome.status,
			outcome.failures.size()));
		_ApplyOutcome(*tests, outcome);
	}

	BString line(B_TRANSLATE("Testing %target%" B_UTF8_ELLIPSIS));
	line.ReplaceFirst("%target%", fRunTarget.c_str());
	_Log(line.String());
	_UpdateStatus();
	return true;
}


void
TestsNavigatorView::_ProcessOutput(const char* line)
{
	if (fJob == kJobNone || fJobGeneration != fGeneration)
		return;

	if (fJob == kJobList)
		fOutput.push_back(line);
	else
		_RunOutput(line);
}


void
TestsNavigatorView::_ProcessFinished(int32 exitCode)
{
	const Job job = fJob;
	const bool current = fJobGeneration == fGeneration;
	const bool forRun = fJobForRun;
	fJob = kJobNone;
	fJobForRun = false;

	if (job == kJobList) {
		if (current)
			_ListFinished(exitCode);
		if (forRun && fRunActive) {
			if (current && exitCode == 0 && !fRunStopped)
				fRunListed = true;
			else
				_EndRun(exitCode, false);
		}
	} else if (job == kJobRun) {
		if (current)
			_RunProcessFinished(exitCode);
		if (fRunActive)
			_EndRun(exitCode, current);
	}

	fOutput.clear();
	fJobStopped = false;
	_StartNext();
	_UpdateStatus();
	_UpdateRunButton();
}


void
TestsNavigatorView::_ListFinished(int32 exitCode)
{
	TargetTests* tests = _FindTarget(fJobTarget);
	if (tests == NULL)
		return;

	if (exitCode != 0) {
		if (!fJobStopped) {
			// The runner's own words, such as a missing library.
			for (const std::string& line : fOutput)
				_Log(line.c_str());
			BString line;
			if (exitCode == kExitNotExecutable) {
				line = B_TRANSLATE("Could not execute the test runner of "
					"%target%.");
			} else {
				line = B_TRANSLATE("Listing the tests of %target% failed "
					"with exit code %code%.");
				line.ReplaceFirst("%code%", CountText(exitCode));
			}
			line.ReplaceFirst("%target%", fJobTarget.c_str());
			_Log(line.String());
		}
		if (tests->state != kListed && !fJobStopped) {
			tests->state = kListFailed;
			_RebuildTree();
		}
		return;
	}

	std::string output;
	for (const std::string& line : fOutput) {
		output += line;
		output += '\n';
	}
	const std::vector<std::string> names = HaikuCode::ParseTestList(output);
	const bool changed = tests->state != kListed || tests->tests != names;
	tests->state = kListed;
	tests->tests = names;

	// Outcomes of tests that are gone are dropped.
	for (std::map<std::string, TestOutcome>::iterator it
			= tests->outcomes.begin(); it != tests->outcomes.end();) {
		if (std::find(names.begin(), names.end(), it->first) == names.end())
			it = tests->outcomes.erase(it);
		else
			++it;
	}

	if (changed)
		_RebuildTree();
}


// Feeds the parser; the outcomes a line changed are shown, failed and
// errored results with their details and the summary are logged, and so
// is whatever the parser does not understand, such as a test's own output.
void
TestsNavigatorView::_RunOutput(const std::string& line)
{
	const HaikuCode::TestSummary before = fParser.Summary();
	if (!fParser.AddLine(line)) {
		_Log(line.c_str());
		return;
	}

	const HaikuCode::TestSummary& summary = fParser.Summary();
	if (summary.seen && (!before.seen || summary.ran != before.ran
			|| summary.passed != before.passed
			|| summary.failed != before.failed
			|| summary.errors != before.errors)) {
		_Log(line.c_str());
		return;
	}

	TargetTests* tests = _FindTarget(fJobTarget);
	const bool detail = !line.empty() && line[0] == ' ';
	bool failed = false;
	const std::vector<TestOutcome>& outcomes = fParser.Outcomes();
	for (size_t i = 0; i < outcomes.size(); i++) {
		const TestOutcome& outcome = outcomes[i];
		const std::pair<TestStatus, size_t> seen(outcome.status,
			outcome.failures.size());
		if (i < fSeen.size() && fSeen[i] == seen)
			continue;
		if (i < fSeen.size())
			fSeen[i] = seen;
		else
			fSeen.push_back(seen);

		failed = failed || outcome.status == TestStatus::Failed
			|| outcome.status == TestStatus::Error;
		if (tests != NULL)
			_ApplyOutcome(*tests, outcome);
	}

	if (detail || failed)
		_Log(line.c_str());
}


// Tests that were expected but never reported are not run after all,
// except, when the process died, the one it was running: an error.
void
TestsNavigatorView::_RunProcessFinished(int32 exitCode)
{
	TargetTests* tests = _FindTarget(fJobTarget);
	if (tests == NULL)
		return;

	std::vector<size_t> running;
	const std::vector<TestOutcome>& outcomes = fParser.Outcomes();
	for (size_t i = 0; i < outcomes.size(); i++) {
		if (outcomes[i].status == TestStatus::Running)
			running.push_back(i);
	}

	const int32 errorIndex = fParser.ProcessEnded(fJobStopped
		|| fRunStopped);
	for (size_t index : running) {
		TestOutcome outcome = outcomes[index];
		if ((int32)index == errorIndex) {
			BString text(B_TRANSLATE("The test runner ended while running "
				"this test (exit code %code%)."));
			text.ReplaceFirst("%code%", CountText(exitCode));
			TestFailure failure;
			failure.message = text.String();
			outcome.failures.push_back(failure);

			BString line(B_TRANSLATE("%test%: ERROR: %message%"));
			line.ReplaceFirst("%test%", outcome.name.c_str());
			line.ReplaceFirst("%message%", text.String());
			_Log(line.String());
		}
		_ApplyOutcome(*tests, outcome);
	}
}


// Ends the run that RunTests() asked for. ran: the run's process ran to
// its end for the current project, so its summary counts.
void
TestsNavigatorView::_EndRun(int32 exitCode, bool ran)
{
	if (!fRunActive)
		return;

	const HaikuCode::TestSummary& summary = fParser.Summary();
	const bool hasSummary = ran && summary.seen;
	if (hasSummary) {
		fRunSummary = B_TRANSLATE("%passed% passed, %failed% failed, "
			"%errors% errors");
		fRunSummary.ReplaceFirst("%passed%", CountText(summary.passed));
		fRunSummary.ReplaceFirst("%failed%", CountText(summary.failed));
		fRunSummary.ReplaceFirst("%errors%", CountText(summary.errors));
	}

	const std::string target = fRunTarget;
	fRunActive = false;
	fRunListed = false;
	fRunStopped = false;
	fRunTarget.clear();
	fRunName.clear();
	fRunCount = 0;
	_PostFinished(target.c_str(), exitCode, hasSummary ? &summary : NULL);
}


void
TestsNavigatorView::_PostFinished(const char* target, int32 exitCode,
	const HaikuCode::TestSummary* summary)
{
	if (Window() == NULL)
		return;

	BMessage message(kMsgTestsFinished);
	message.AddString("target", target);
	message.AddInt32("exit_code", exitCode);
	message.AddInt32("passed", summary != NULL ? summary->passed : -1);
	message.AddInt32("failed", summary != NULL ? summary->failed : -1);
	message.AddInt32("errors", summary != NULL ? summary->errors : -1);
	Window()->PostMessage(&message);
}


// Records the outcome and shows it: in place when the test has an item,
// else by rebuilding the tree.
void
TestsNavigatorView::_ApplyOutcome(TargetTests& target,
	const TestOutcome& outcome)
{
	target.outcomes[outcome.name] = outcome;

	if (std::find(target.tests.begin(), target.tests.end(), outcome.name)
			== target.tests.end()) {
		target.tests.push_back(outcome.name);
		_RebuildTree();
		return;
	}

	std::map<std::pair<std::string, std::string>, TestListItem*>::iterator
		found = fTestItems.find(std::make_pair(target.name, outcome.name));
	if (found == fTestItems.end()) {
		_RebuildTree();
		return;
	}

	TestListItem* item = found->second;
	item->SetStatus(outcome.status);
	_SetFailureItems(item, outcome);
	_UpdateAncestors(item);
	fListView->Invalidate();
}


// Every target with its suites and tests; the selection is kept when its
// item is still there.
void
TestsNavigatorView::_RebuildTree()
{
	TestListItem* selected = dynamic_cast<TestListItem*>(
		fListView->ItemAt(fListView->CurrentSelection()));
	TestListItem::Kind selectedKind = TestListItem::kTargetKind;
	BString selectedTarget;
	BString selectedName;
	const bool hadSelection = selected != NULL;
	if (selected != NULL) {
		selectedKind = selected->ItemKind();
		selectedTarget = selected->Target();
		selectedName = selected->Name();
	}

	_EmptyList();
	for (const TargetTests& target : fTargets)
		_AddTargetItems(target);

	if (!hadSelection || selectedKind == TestListItem::kFailureKind)
		return;
	for (int32 i = 0; i < fListView->FullListCountItems(); i++) {
		TestListItem* item = dynamic_cast<TestListItem*>(
			fListView->FullListItemAt(i));
		if (item != NULL && item->ItemKind() == selectedKind
			&& selectedTarget == item->Target()
			&& selectedName == item->Name()) {
			const int32 index = fListView->IndexOf(item);
			if (index >= 0)
				fListView->Select(index);
			break;
		}
	}
}


void
TestsNavigatorView::_AddTargetItems(const TargetTests& target)
{
	BString label;
	switch (target.state) {
		case kNotBuilt:
			label = B_TRANSLATE("%target% (not built yet)");
			break;
		case kListFailed:
			label = B_TRANSLATE("%target% (could not list the tests)");
			break;
		case kUnlisted:
		case kListed:
			label = "%target%";
			break;
	}
	label.ReplaceFirst("%target%", target.name.c_str());

	TestListItem* targetItem = new (std::nothrow) TestListItem(
		TestListItem::kTargetKind, label.String(), 0, target.name.c_str(),
		"");
	if (targetItem == NULL)
		return;
	if (!fListView->AddItem(targetItem)) {
		delete targetItem;
		return;
	}

	TestNode root;
	for (const std::string& test : target.tests) {
		std::vector<std::string> suites;
		std::string testName;
		HaikuCode::SplitTestName(test, suites, testName);
		TestNode* node = &root;
		std::string path;
		for (const std::string& suite : suites) {
			path += path.empty() ? suite : "/" + suite;
			node = ChildNode(*node, suite, path, false);
		}
		ChildNode(*node, testName, test, true);
	}

	_AddTestItems(target, root, targetItem, 1);
	_UpdateAggregates(targetItem);
}


// AddUnder() inserts right after the superitem, before its other children,
// so every level is added last to first; a node's own children follow it
// once it is in the list.
void
TestsNavigatorView::_AddTestItems(const TargetTests& target,
	const TestNode& node, TestListItem* parent, uint32 level)
{
	for (size_t i = node.children.size(); i > 0; i--) {
		const TestNode& child = node.children[i - 1];
		TestListItem* item = new (std::nothrow) TestListItem(child.isTest
				? TestListItem::kTestKind : TestListItem::kSuiteKind,
			child.label.c_str(), level, target.name.c_str(),
			child.name.c_str());
		if (item == NULL)
			continue;
		if (!fListView->AddUnder(item, parent)) {
			delete item;
			continue;
		}
		if (!child.isTest) {
			_AddTestItems(target, child, item, level + 1);
			continue;
		}

		fTestItems[std::make_pair(target.name, child.name)] = item;
		std::map<std::string, TestOutcome>::const_iterator found
			= target.outcomes.find(child.name);
		if (found != target.outcomes.end()) {
			item->SetStatus(found->second.status);
			_SetFailureItems(item, found->second);
		}
	}
}


// Replaces the failure children of a test's item with the outcome's.
void
TestsNavigatorView::_SetFailureItems(TestListItem* item,
	const TestOutcome& outcome)
{
	for (int32 i = fListView->CountItemsUnder(item, true) - 1; i >= 0; i--) {
		BListItem* child = fListView->ItemUnderAt(item, true, i);
		if (child != NULL && fListView->RemoveItem(child))
			delete child;
	}

	const uint32 level = item->OutlineLevel() + 1;
	for (size_t i = outcome.failures.size(); i > 0; i--) {
		const TestFailure& failure = outcome.failures[i - 1];
		TestListItem* failureItem = new (std::nothrow) TestListItem(
			TestListItem::kFailureKind, FailureLabel(failure).String(),
			level, item->Target(), "");
		if (failureItem == NULL)
			continue;
		failureItem->SetLocation(_FailurePath(failure.file).c_str(),
			failure.line);
		if (!fListView->AddUnder(failureItem, item))
			delete failureItem;
	}
}


void
TestsNavigatorView::_UpdateAncestors(TestListItem* item)
{
	for (BListItem* parent = fListView->Superitem(item); parent != NULL;
			parent = fListView->Superitem(parent)) {
		TestListItem* parentItem = dynamic_cast<TestListItem*>(parent);
		if (parentItem != NULL)
			parentItem->SetStatus(_ChildrenStatus(parentItem));
	}
}


// The worst status of the item's suites and tests: Running if any, else
// Failed if any, else Passed if all passed, else NotRun.
TestStatus
TestsNavigatorView::_ChildrenStatus(TestListItem* item)
{
	bool any = false;
	bool running = false;
	bool failed = false;
	bool allPassed = true;
	const int32 count = fListView->CountItemsUnder(item, true);
	for (int32 i = 0; i < count; i++) {
		TestListItem* child = dynamic_cast<TestListItem*>(
			fListView->ItemUnderAt(item, true, i));
		if (child == NULL || child->ItemKind() == TestListItem::kFailureKind)
			continue;
		any = true;
		const TestStatus status = child->Status();
		running = running || status == TestStatus::Running;
		failed = failed || status == TestStatus::Failed
			|| status == TestStatus::Error;
		allPassed = allPassed && status == TestStatus::Passed;
	}

	if (running)
		return TestStatus::Running;
	if (failed)
		return TestStatus::Failed;
	if (any && allPassed)
		return TestStatus::Passed;
	return TestStatus::NotRun;
}


// Sets the status of a target or suite and of every suite below it from
// their tests.
void
TestsNavigatorView::_UpdateAggregates(TestListItem* item)
{
	if (item->ItemKind() == TestListItem::kTestKind
		|| item->ItemKind() == TestListItem::kFailureKind) {
		return;
	}

	const int32 count = fListView->CountItemsUnder(item, true);
	for (int32 i = 0; i < count; i++) {
		TestListItem* child = dynamic_cast<TestListItem*>(
			fListView->ItemUnderAt(item, true, i));
		if (child != NULL)
			_UpdateAggregates(child);
	}
	item->SetStatus(_ChildrenStatus(item));
}


void
TestsNavigatorView::_EmptyList()
{
	fTestItems.clear();
	// Removing from the end deletes children before their parents, so
	// every item is removed exactly once.
	for (int32 i = fListView->FullListCountItems() - 1; i >= 0; i--)
		delete fListView->RemoveItem(i);
}


std::string
TestsNavigatorView::_FailurePath(const std::string& file) const
{
	if (file.empty() || file[0] == '/')
		return file;
	return fDirectory + "/" + file;
}


void
TestsNavigatorView::_UpdateStatus()
{
	if (!fHasProject) {
		fStatusView->SetText(B_TRANSLATE("No project"));
		return;
	}
	if (fTargets.empty()) {
		fStatusView->SetText(B_TRANSLATE("No unit-test target"));
		return;
	}
	if (fJob == kJobRun) {
		BString text;
		if (fRunCount == 1)
			text = B_TRANSLATE("Running 1 test" B_UTF8_ELLIPSIS);
		else {
			text = B_TRANSLATE("Running %count% tests" B_UTF8_ELLIPSIS);
			text.ReplaceFirst("%count%", CountText(fRunCount));
		}
		fStatusView->SetText(text.String());
		return;
	}
	if (fJob == kJobList) {
		fStatusView->SetText(B_TRANSLATE("Listing tests" B_UTF8_ELLIPSIS));
		return;
	}
	if (!fRunSummary.IsEmpty()) {
		fStatusView->SetText(fRunSummary.String());
		return;
	}

	bool allNotBuilt = true;
	int32 count = 0;
	for (const TargetTests& target : fTargets) {
		allNotBuilt = allNotBuilt && target.state == kNotBuilt;
		count += (int32)target.tests.size();
	}
	if (allNotBuilt) {
		fStatusView->SetText(B_TRANSLATE("Not built yet"));
		return;
	}
	if (count == 1) {
		fStatusView->SetText(B_TRANSLATE("1 test"));
		return;
	}
	BString text(B_TRANSLATE("%count% tests"));
	text.ReplaceFirst("%count%", CountText(count));
	fStatusView->SetText(text.String());
}


void
TestsNavigatorView::_UpdateRunButton()
{
	fRunButton->SetEnabled(fHasProject && !fTargets.empty() && !fRunActive);
}


// Asks the window to build and run the selected target, suite or test (a
// failure stands for its test), or every target without a selection.
void
TestsNavigatorView::_RunSelection()
{
	if (Window() == NULL)
		return;

	TestListItem* item = dynamic_cast<TestListItem*>(
		fListView->ItemAt(fListView->CurrentSelection()));
	if (item != NULL && item->ItemKind() == TestListItem::kFailureKind)
		item = dynamic_cast<TestListItem*>(fListView->Superitem(item));

	BMessage message(kMsgTest);
	if (item != NULL) {
		message.AddString("target", item->Target());
		if (item->Name()[0] != '\0')
			message.AddString("name", item->Name());
	}
	Window()->PostMessage(&message);
}


// A failure opens at its line; a test at its first failure with one.
void
TestsNavigatorView::_OpenItem()
{
	TestListItem* item = dynamic_cast<TestListItem*>(
		fListView->ItemAt(fListView->CurrentSelection()));
	if (item == NULL || Window() == NULL)
		return;

	if (item->ItemKind() == TestListItem::kTestKind) {
		TestListItem* located = NULL;
		const int32 count = fListView->CountItemsUnder(item, true);
		for (int32 i = 0; i < count && located == NULL; i++) {
			TestListItem* child = dynamic_cast<TestListItem*>(
				fListView->ItemUnderAt(item, true, i));
			if (child != NULL && child->Path()[0] != '\0'
				&& child->Line() > 0) {
				located = child;
			}
		}
		item = located;
	}
	if (item == NULL || item->ItemKind() != TestListItem::kFailureKind
		|| item->Path()[0] == '\0' || item->Line() < 1) {
		return;
	}

	// No column: the window selects the whole line.
	BMessage message(kMsgOpenFileAtLine);
	message.AddString("path", item->Path());
	message.AddInt32("line", item->Line());
	Window()->PostMessage(&message);
}


void
TestsNavigatorView::_Log(const char* line)
{
	if (Window() == NULL)
		return;

	BMessage message(kMsgLogLine);
	message.AddString("line", line);
	Window()->PostMessage(&message);
}
