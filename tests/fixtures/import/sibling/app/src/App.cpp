// SiblingApp, a ProjectImportTest fixture: uses the library in ../lib.
#include "App.h"

#include <mylib/Alpha.h>


int
RunApp()
{
	return Alpha() + Beta();
}


int
main()
{
	return RunApp();
}
