/*
 * Copyright 2026, HaikuCode contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef TESTS_NAVIGATOR_VIEW_H
#define TESTS_NAVIGATOR_VIEW_H


#include <GroupView.h>
#include <String.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "Project.h"
#include "TestOutput.h"


class BButton;
class BOutlineListView;
class BStringView;
class BuildRunner;
class TestListItem;
struct TestNode;


// The Tests navigator: per unit-test target its suites and tests, as the
// target's built runner lists them with "--list", each with the status of
// its latest run and its failures. Run posts kMsgTest to the window, which
// builds the target before it calls RunTests(); double-clicking a failure
// posts kMsgOpenFileAtLine. Result lines go out as kMsgLogLine and the end
// of every RunTests() as exactly one kMsgTestsFinished. One process at a
// time: a discovery asked for while one runs waits for it, and a
// RunTests() waits for a running discovery; a second RunTests() while one
// is in progress is refused (logged, and finished at once).
class TestsNavigatorView : public BGroupView {
public:
								TestsNavigatorView();
	virtual						~TestsNavigatorView();

	virtual	void				AttachedToWindow();
	virtual	void				MessageReceived(BMessage* message);

			void				SetProject(const HaikuCode::Project& project);
									// Remembers the directory and the
									// unit-test targets, and discovers the
									// tests of those whose product exists
									// at the path given to
									// SetProductPath(). The same project
									// again keeps what was found.
			void				Clear();
			void				SetProductPath(const char* target,
									const char* productPath);
			void				Discover(const char* target);
									// Runs "--list"; coalesced.
			void				RunTests(const char* target,
									const char* name);
									// name: a test's full name or a suite
									// path, NULL or empty for all. Lists
									// the tests first, as the window has
									// just built the product.
			void				Stop();
									// SIGTERM to a run's process; a run
									// still waiting ends without starting.
			void				KillHard();
									// SIGKILL to a run's process.
			bool				IsRunning() const;
									// A process runs or a run is waiting.

private:
			enum ListState {
				kNotBuilt,
				kUnlisted,
				kListed,
				kListFailed
			};

			enum Job {
				kJobNone,
				kJobList,
				kJobRun
			};

			struct TargetTests {
				std::string		name;
				ListState		state = kNotBuilt;
				std::vector<std::string> tests;
					// Full names, in the runner's order.
				std::map<std::string, HaikuCode::TestOutcome> outcomes;
					// The latest outcome of each test that has one.
			};

			TargetTests*		_FindTarget(const std::string& name);
			std::string			_ProductPath(const std::string& target)
									const;
			bool				_ProductExists(const std::string& target)
									const;

			void				_StartNext();
			bool				_StartList(const std::string& target,
									bool forRun);
			bool				_StartTestRun();
			void				_ProcessOutput(const char* line);
			void				_ProcessFinished(int32 exitCode);
			void				_ListFinished(int32 exitCode);
			void				_RunOutput(const std::string& line);
			void				_RunProcessFinished(int32 exitCode);
			void				_EndRun(int32 exitCode, bool ran);
			void				_PostFinished(const char* target,
									int32 exitCode,
									const HaikuCode::TestSummary* summary);

			void				_ApplyOutcome(TargetTests& target,
									const HaikuCode::TestOutcome& outcome);
			void				_RebuildTree();
			void				_AddTargetItems(const TargetTests& target);
			void				_AddTestItems(const TargetTests& target,
									const TestNode& node,
									TestListItem* parent, uint32 level);
			void				_SetFailureItems(TestListItem* item,
									const HaikuCode::TestOutcome& outcome);
			void				_UpdateAncestors(TestListItem* item);
			HaikuCode::TestStatus _ChildrenStatus(TestListItem* item);
			void				_UpdateAggregates(TestListItem* item);
			void				_EmptyList();
			std::string			_FailurePath(const std::string& file) const;

			void				_UpdateStatus();
			void				_UpdateRunButton();
			void				_RunSelection();
			void				_OpenItem();
			void				_Log(const char* line);

			BOutlineListView*	fListView;
			BStringView*		fStatusView;
			BButton*			fRunButton;
			BuildRunner*		fRunner;

			bool				fHasProject;
			std::string			fDirectory;
			std::vector<TargetTests> fTargets;
				// In the project's order.
			std::map<std::string, std::string> fProductPaths;
			std::vector<std::string> fPendingDiscoveries;
			std::map<std::pair<std::string, std::string>, TestListItem*>
								fTestItems;
				// (target, full name) to the test's item.

			Job					fJob;
			std::string			fJobTarget;
			bool				fJobForRun;
			bool				fJobStopped;
				// Stop() or Clear(): no failure is logged.
			uint32				fGeneration;
				// Bumped by Clear() and by SetProject() for another
				// project.
			uint32				fJobGeneration;
				// fGeneration when the running process started.
			std::vector<std::string> fOutput;
				// The lines of a running "--list".

			bool				fRunActive;
			bool				fRunListed;
			bool				fRunStopped;
			std::string			fRunTarget;
			std::string			fRunName;
			int32				fRunCount;
			HaikuCode::TestOutputParser fParser;
			std::vector<std::pair<HaikuCode::TestStatus, size_t> >
								fSeen;
				// Per parser outcome, its status and failure count as last
				// applied, to find what a line changed.
			BString				fRunSummary;
				// "N passed, ..." of the latest run, empty when none.
};


#endif	// TESTS_NAVIGATOR_VIEW_H
