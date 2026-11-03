# UnitTestDemo

A small HaikuCode project that exists to exercise the less common paths of the Tests navigator, again and again, on Haiku: a failing test, a crashing test (the ERROR path), a test that never finishes (for Stop) and two unit-test targets (for queued target runs). It has no application target and does nothing useful on its own.

The project was generated with the core's own `CreateUnitTestTarget` (the same code as File > New Unit Test Target...), so `UnitTestDemo.hcproj` is in the writer's canonical form and the two `TestRunner.cpp` files are exactly as generated. Only the `<Name>Test.h` and `<Name>Test.cpp` files were edited by hand.

## Requirements

CppUnit from HaikuPorts must be installed on the machine that builds:

```
pkgman install cppunit_devel
```

## Targets and expected outcomes

Both targets are of type `unit-test`, link `-lcppunit` and have a scheme of the same name with the Debug configuration.

`DemoTests` (`tests/DemoTests/`), suite `DemoTestsTest`, in list order:

| Test | What it does | Expected in the Tests navigator |
|---|---|---|
| `Passes` | `CPPUNIT_ASSERT_EQUAL(4, 2 + 2)` | OK, green |
| `Fails` | `CPPUNIT_ASSERT_EQUAL_MESSAGE("this test fails on purpose", 5, 2 + 2)` | FAILED, red, with the failure line `DemoTestsTest.cpp:<line>: equality assertion failed - Expected: 5 - Actual  : 4 - this test fails on purpose`; a double-click on that failure line (or on the `Fails` row, which opens its first failure) opens `DemoTestsTest.cpp` with the assertion's line selected |
| `Crashes` | Writes through a NULL pointer read from a `volatile`, so the compiler cannot remove the store | ERROR, red: the runner process dies with a segmentation fault, so it prints no result line for this test and no summary line, and exits by a signal instead of with 0, 1 or 2 |
| `PassesToo` | `CPPUNIT_ASSERT(true)` | OK when run on its own; in a run of the whole target or suite it is never reached, because the process has already died at `Crashes`, and should stay not run (grey ring) rather than be reported as passed |

`HangTests` (`tests/HangTests/`), suite `HangTestsTest`, in list order:

| Test | What it does | Expected in the Tests navigator |
|---|---|---|
| `Passes` | `CPPUNIT_ASSERT_EQUAL(4, 2 + 2)` | OK, green |
| `HangsForever` | Ignores SIGTERM, then loops forever, sleeping 100 ms per iteration with `std::this_thread::sleep_for` (it does not burn CPU) | Stays amber (running) and the run never finishes until Stop is pressed; Stop then needs the SIGKILL escalation to end it |

`HangsForever` ignores SIGTERM on purpose, to exercise Stop's escalation to SIGKILL. Product > Stop (Cmd+.) first sends SIGTERM to the runner's process group, which the test ignores; after a grace period of 3 seconds (the one-shot `BMessageRunner` of 3000000 microseconds that `MainWindow::_Stop()` starts) the IDE sends SIGKILL and the console shows `Process ignored SIGTERM; killed.`. This is the path for a test run: `MainWindow` kills the Tests navigator's runner when a test run is active, and the build runner otherwise, with the same 3 seconds and the same message. The separate `kStopGracePeriod` of 3 seconds in `src/app/BuildRunner.cpp` applies only when the build runner is destroyed (quitting the IDE), not to Stop.

## Running

- All targets: Product > Test (Cmd+U), or the Tests navigator's Run button with nothing selected. Each target is built and then run before the next target is built (one runner process runs at a time), so this is the queued-targets case. `HangTests` never finishes, so a run of everything ends only with Stop.
- One target: select `DemoTests` or `HangTests` in the Tests navigator (Cmd+6) and press Run.
- One suite or one test: select it in the navigator and press Run; for example `DemoTestsTest/PassesToo` alone passes, and `HangTestsTest/Passes` alone finishes normally.

From a Terminal the runner speaks the same protocol the IDE uses: `DemoTests --list` prints the four test names, `DemoTests` runs them all, `DemoTests DemoTestsTest/Fails` runs one.

## The Debugger window

On Haiku a crashing program normally opens the debug server's alert (the Debugger window, which offers to debug the program, save a report or terminate it). While that window is open the crashed runner process has not exited yet, so the test run is blocked and the navigator keeps `Crashes` amber until the window is dismissed. Choose to terminate the program to let the run finish and the ERROR be reported. Killing the crashed runner from a Terminal ends the run too, and the test ends red with the detail "The test runner ended while running this test (exit code 137)." (seen on Haiku), but it leaves Haiku's Debugger alert on screen, to be dismissed by hand.
