// SubDirApp, a ProjectImportTest fixture: finds Shared.h through the
// SEARCH_SOURCE directory shared, which jam passes with -I.
#include "App.h"

#include "Shared.h"


int
RunApp()
{
	return SharedValue();
}
