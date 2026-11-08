/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "VariableTreeTest.h"

#include <string>
#include <vector>

#include <cppunit/TestAssert.h>
#include <cppunit/TestCaller.h>
#include <cppunit/TestSuite.h>

#include "GdbMi.h"
#include "TestUtilities.h"
#include "VariableTree.h"


using namespace HiLo;
using namespace HiLoTest;


// Replies of gdb 17.2 on Haiku (hrev60299, x86_64), recorded on 2026-11-03
// with "gdb --interpreter=mi2 -q" in synchronous MI mode on a program built
// with g++ 13.3.0 -g -O0, stopped in main() before "point.x = 11;":
//
//	struct Point { int x; int y; };
//	struct Rect { Point topLeft; Point size; };
//	class Shape { public: ... const char* fName; protected: int fId; };
//	class Circle : public Shape { public: double fRadius;
//		private: Point fCenter; };
//	Point point = { 1, 2 }; Rect rect = ...; Circle circle;
//	Shape* shape = &circle; Point* pointer = &point;
//	int numbers[3] = { 5, 6, 7 }; std::string text = "hello";
//	BString bstring("world");
//
// The tokens of the commands are left out. In the first recording point is
// var1, rect var2, circle var3, shape var4, pointer var5, numbers var6, text
// var7 and bstring var8; in the second point is var1, pointer var2, text
// var3, bstring var4 and area var5.

static const char* kCreatePoint = "^done,name=\"var1\",numchild=\"1\","
	"value=\"{...}\",type=\"Point\",thread-id=\"1\",has_more=\"0\"";
static const char* kCreateCircle = "^done,name=\"var3\",numchild=\"3\","
	"value=\"{...}\",type=\"Circle\",thread-id=\"1\",has_more=\"0\"";
static const char* kCreateShape = "^done,name=\"var4\",numchild=\"2\","
	"value=\"0x7f0004083900\",type=\"Shape *\",thread-id=\"1\","
	"has_more=\"0\"";
static const char* kCreateNumbers = "^done,name=\"var6\",numchild=\"3\","
	"value=\"[3]\",type=\"int [3]\",thread-id=\"1\",has_more=\"0\"";
static const char* kCreateText = "^done,name=\"var7\",numchild=\"2\","
	"value=\"{...}\",type=\"std::string\",thread-id=\"1\",has_more=\"0\"";
static const char* kCreateBString = "^done,name=\"var8\",numchild=\"1\","
	"value=\"{...}\",type=\"BString\",thread-id=\"1\",has_more=\"0\"";

static const char* kPointChildren = "^done,numchild=\"1\",children=["
	"child={name=\"var1.public\",exp=\"public\",numchild=\"2\",value=\"\","
	"thread-id=\"1\"}],has_more=\"0\"";
static const char* kPointPublic = "^done,numchild=\"2\",children=["
	"child={name=\"var1.public.x\",exp=\"x\",numchild=\"0\",value=\"1\","
	"type=\"int\",thread-id=\"1\"},"
	"child={name=\"var1.public.y\",exp=\"y\",numchild=\"0\",value=\"2\","
	"type=\"int\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCircleChildren = "^done,numchild=\"3\",children=["
	"child={name=\"var3.Shape\",exp=\"Shape\",numchild=\"2\","
	"value=\"{...}\",type=\"Shape\",thread-id=\"1\"},"
	"child={name=\"var3.public\",exp=\"public\",numchild=\"1\",value=\"\","
	"thread-id=\"1\"},"
	"child={name=\"var3.private\",exp=\"private\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCircleShape = "^done,numchild=\"2\",children=["
	"child={name=\"var3.Shape.public\",exp=\"public\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"},"
	"child={name=\"var3.Shape.protected\",exp=\"protected\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCirclePublic = "^done,numchild=\"1\",children=["
	"child={name=\"var3.public.fRadius\",exp=\"fRadius\",numchild=\"0\","
	"value=\"2.5\",type=\"double\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCirclePrivate = "^done,numchild=\"1\",children=["
	"child={name=\"var3.private.fCenter\",exp=\"fCenter\",numchild=\"1\","
	"value=\"{...}\",type=\"Point\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kShapePublic = "^done,numchild=\"1\",children=["
	"child={name=\"var3.Shape.public.fName\",exp=\"fName\",numchild=\"1\","
	"value=\"0x601e61 \\\"circle\\\"\",type=\"const char *\","
	"thread-id=\"1\"}],has_more=\"0\"";
static const char* kShapeProtected = "^done,numchild=\"1\",children=["
	"child={name=\"var3.Shape.protected.fId\",exp=\"fId\",numchild=\"0\","
	"value=\"7\",type=\"int\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCenterChildren = "^done,numchild=\"1\",children=["
	"child={name=\"var3.private.fCenter.public\",exp=\"public\","
	"numchild=\"2\",value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kShapePointerChildren = "^done,numchild=\"2\",children=["
	"child={name=\"var4.public\",exp=\"public\",numchild=\"1\",value=\"\","
	"thread-id=\"1\"},"
	"child={name=\"var4.protected\",exp=\"protected\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kShapePointerPublic = "^done,numchild=\"1\",children=["
	"child={name=\"var4.public.fName\",exp=\"fName\",numchild=\"1\","
	"value=\"0x601e61 \\\"circle\\\"\",type=\"const char *\","
	"thread-id=\"1\"}],has_more=\"0\"";
// Recorded the same way in a third run.
static const char* kShapePointerProtected = "^done,numchild=\"1\",children=["
	"child={name=\"var4.protected.fId\",exp=\"fId\",numchild=\"0\","
	"value=\"7\",type=\"int\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kNumbersChildren = "^done,numchild=\"3\",children=["
	"child={name=\"var6.0\",exp=\"0\",numchild=\"0\",value=\"5\","
	"type=\"int\",thread-id=\"1\"},"
	"child={name=\"var6.1\",exp=\"1\",numchild=\"0\",value=\"6\","
	"type=\"int\",thread-id=\"1\"},"
	"child={name=\"var6.2\",exp=\"2\",numchild=\"0\",value=\"7\","
	"type=\"int\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kTextChildren = "^done,numchild=\"2\",children=["
	"child={name=\"var7.public\",exp=\"public\",numchild=\"1\",value=\"\","
	"thread-id=\"1\"},"
	"child={name=\"var7.private\",exp=\"private\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kBStringChildren = "^done,numchild=\"1\",children=["
	"child={name=\"var8.private\",exp=\"private\",numchild=\"1\","
	"value=\"\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kNoChildren = "^done,numchild=\"0\",has_more=\"0\"";
// After "numbers[1] = 66;", with var6 expanded.
static const char* kNumbersChanged = "^done,changelist=[{name=\"var6.1\","
	"value=\"66\",in_scope=\"true\",type_changed=\"false\",has_more=\"0\"}]";
static const char* kNothingChanged = "^done,changelist=[]";

// The second recording.
static const char* kCreatePointer = "^done,name=\"var2\",numchild=\"1\","
	"value=\"0x7f0004083c14\",type=\"Point *\",thread-id=\"1\","
	"has_more=\"0\"";
static const char* kPointerChildren = "^done,numchild=\"1\",children=["
	"child={name=\"var2.public\",exp=\"public\",numchild=\"2\",value=\"\","
	"thread-id=\"1\"}],has_more=\"0\"";
static const char* kPointerPublic = "^done,numchild=\"2\",children=["
	"child={name=\"var2.public.x\",exp=\"x\",numchild=\"0\",value=\"1\","
	"type=\"int\",thread-id=\"1\"},"
	"child={name=\"var2.public.y\",exp=\"y\",numchild=\"0\",value=\"2\","
	"type=\"int\",thread-id=\"1\"}],has_more=\"0\"";
static const char* kCreateArea = "^done,name=\"var5\",numchild=\"0\","
	"value=\"115125334\",type=\"int\",thread-id=\"1\",has_more=\"0\"";
// After "point.x = 11;", with point and pointer expanded.
static const char* kPointChanged = "^done,changelist=["
	"{name=\"var2.public.x\",value=\"11\",in_scope=\"true\","
	"type_changed=\"false\",has_more=\"0\"},"
	"{name=\"var1.public.x\",value=\"11\",in_scope=\"true\","
	"type_changed=\"false\",has_more=\"0\"}]";
// Stepped into Area(const Rect& rect), rect created there as var6 ...
static const char* kCreateAreaRect = "^done,name=\"var6\",numchild=\"1\","
	"value=\"{...}\",type=\"const Rect &\",thread-id=\"1\",has_more=\"0\"";
static const char* kAreaRectChildren = "^done,numchild=\"1\",children=["
	"child={name=\"var6.public\",exp=\"public\",numchild=\"2\",value=\"\","
	"thread-id=\"1\"}],has_more=\"0\"";
static const char* kAreaRectPublic = "^done,numchild=\"2\",children=["
	"child={name=\"var6.public.topLeft\",exp=\"topLeft\",numchild=\"1\","
	"value=\"{...}\",type=\"Point\",thread-id=\"1\"},"
	"child={name=\"var6.public.size\",exp=\"size\",numchild=\"1\","
	"value=\"{...}\",type=\"Point\",thread-id=\"1\"}],has_more=\"0\"";
// ... and -exec-finish returned to main.
static const char* kAreaRectOutOfScope = "^done,changelist=[{name=\"var6\","
	"in_scope=\"false\",type_changed=\"false\",has_more=\"0\"}]";

// gdb's documented form of a type change (not recorded: the test program
// has no object whose type changes).
static const char* kTypeChanged = "^done,changelist=[{name=\"var1\","
	"value=\"{...}\",in_scope=\"true\",type_changed=\"true\","
	"new_type=\"Rect\",new_num_children=\"1\",has_more=\"0\"}]";

static const char* kCreateFailed
	= "^error,msg=\"-var-create: unable to create variable object\"";


static MiValue
Results(const std::string& line)
{
	MiRecord record;
	ParseMiLine(line, record);
	CPPUNIT_ASSERT(record.kind == MiRecord::Kind::Result);
	return record.results;
}


static VarObject
Created(const char* reply, const char* expression)
{
	VarObject object;
	CPPUNIT_ASSERT(ParseVarCreate(Results(reply), object));
	object.expression = expression;
	return object;
}


static Variable
Local(const char* name, const char* type, const char* value = "")
{
	Variable local;
	local.name = name;
	local.type = type;
	local.value = value;
	return local;
}


static std::string
Describe(const VariableTree& tree)
{
	return VariableRows(tree.Rows());
}


static std::string
Join(const std::vector<std::string>& items)
{
	std::string text;
	for (const std::string& item : items)
		text += (text.empty() ? "" : " ") + item;
	return text;
}


static std::string
JoinCreates(const VarRequests& requests)
{
	std::string text;
	for (const auto& create : requests.create)
		text += (text.empty() ? "" : " ") + create.second;
	return text;
}


// Creates the locals in order from the recorded replies.
static void
CreateRoots(VariableTree& tree, const std::vector<Variable>& locals,
	const std::vector<const char*>& replies)
{
	VarRequests requests;
	tree.SetLocals(locals, requests);
	CPPUNIT_ASSERT_EQUAL(replies.size(), requests.create.size());
	for (size_t i = 0; i < replies.size(); i++) {
		VarRequests more;
		tree.RootCreated(requests.create[i].first,
			Created(replies[i], requests.create[i].second.c_str()), more);
		CPPUNIT_ASSERT(more.list.empty() && more.remove.empty());
	}
}


static VarRequests
Children(VariableTree& tree, const char* parent, const char* reply)
{
	VarRequests requests;
	tree.SetChildren(parent, ParseVarChildren(Results(reply)), requests);
	return requests;
}


static VarRequests
Expand(VariableTree& tree, const char* object, bool expanded = true)
{
	VarRequests requests;
	tree.SetExpanded(object, expanded, requests);
	return requests;
}


static VarRequests
Update(VariableTree& tree, const char* reply)
{
	VarRequests requests;
	tree.ApplyChanges(ParseVarUpdate(Results(reply)), requests);
	return requests;
}


VariableTreeTest::VariableTreeTest(std::string name)
	:
	CppUnit::TestCase(name)
{
}


void
VariableTreeTest::TestParseReplies()
{
	VarObject circle;
	CPPUNIT_ASSERT(ParseVarCreate(Results(kCreateCircle), circle));
	CPPUNIT_ASSERT_EQUAL(std::string("var3"), circle.name);
	CPPUNIT_ASSERT_EQUAL(std::string(""), circle.expression);
	CPPUNIT_ASSERT_EQUAL(std::string("Circle"), circle.type);
	CPPUNIT_ASSERT_EQUAL(std::string("{...}"), circle.value);
	CPPUNIT_ASSERT_EQUAL(3, circle.childCount);

	VarObject failed;
	CPPUNIT_ASSERT(!ParseVarCreate(Results(kCreateFailed), failed));

	std::vector<VarObject> children = ParseVarChildren(
		Results(kCircleChildren));
	CPPUNIT_ASSERT_EQUAL(size_t(3), children.size());
	CPPUNIT_ASSERT_EQUAL(std::string("var3.Shape"), children[0].name);
	CPPUNIT_ASSERT_EQUAL(std::string("Shape"), children[0].expression);
	CPPUNIT_ASSERT_EQUAL(std::string("Shape"), children[0].type);
	CPPUNIT_ASSERT_EQUAL(2, children[0].childCount);
	CPPUNIT_ASSERT(!IsAccessPseudoChild(children[0]));
	CPPUNIT_ASSERT_EQUAL(std::string("public"), children[1].expression);
	CPPUNIT_ASSERT_EQUAL(std::string(""), children[1].type);
	CPPUNIT_ASSERT(IsAccessPseudoChild(children[1]));
	CPPUNIT_ASSERT(IsAccessPseudoChild(children[2]));

	children = ParseVarChildren(Results(kShapePublic));
	CPPUNIT_ASSERT_EQUAL(size_t(1), children.size());
	CPPUNIT_ASSERT_EQUAL(std::string("0x601e61 \"circle\""),
		children[0].value);
	CPPUNIT_ASSERT_EQUAL(std::string("const char *"), children[0].type);
	CPPUNIT_ASSERT(ParseVarChildren(Results(kNoChildren)).empty());

	std::vector<VarChange> changes = ParseVarUpdate(Results(kPointChanged));
	CPPUNIT_ASSERT_EQUAL(size_t(2), changes.size());
	CPPUNIT_ASSERT_EQUAL(std::string("var2.public.x"), changes[0].name);
	CPPUNIT_ASSERT(changes[0].hasValue);
	CPPUNIT_ASSERT_EQUAL(std::string("11"), changes[0].value);
	CPPUNIT_ASSERT(changes[0].inScope);
	CPPUNIT_ASSERT(!changes[0].typeChanged);
	CPPUNIT_ASSERT_EQUAL(-1, changes[0].newChildCount);
	CPPUNIT_ASSERT_EQUAL(std::string("var1.public.x"), changes[1].name);

	changes = ParseVarUpdate(Results(kAreaRectOutOfScope));
	CPPUNIT_ASSERT_EQUAL(size_t(1), changes.size());
	CPPUNIT_ASSERT(!changes[0].hasValue);
	CPPUNIT_ASSERT(!changes[0].inScope);

	changes = ParseVarUpdate(Results(kTypeChanged));
	CPPUNIT_ASSERT(changes[0].typeChanged);
	CPPUNIT_ASSERT_EQUAL(std::string("Rect"), changes[0].newType);
	CPPUNIT_ASSERT_EQUAL(1, changes[0].newChildCount);

	CPPUNIT_ASSERT(ParseVarUpdate(Results(kNothingChanged)).empty());
}


// Expanding an object lists its pseudo-children public, private and
// protected along with it and shows their members directly under it; base
// classes stay rows of their own, several levels deep.
void
VariableTreeTest::TestClassMembersAndBaseClasses()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	CPPUNIT_ASSERT(requests.remove.empty());
	CreateRoots(tree, { Local("circle", "Circle"),
		Local("text", "std::string"), Local("bstring", "BString") },
		{ kCreateCircle, kCreateText, kCreateBString });
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} +?\n"
		"text = {...} +?\nbstring = {...} +?\n"), Describe(tree));
	CPPUNIT_ASSERT_EQUAL(std::string("var3 var7 var8"),
		Join(tree.RootObjects()));

	requests = Expand(tree, "var3");
	CPPUNIT_ASSERT_EQUAL(std::string("var3"), Join(requests.list));
	// Expanding it again while the list is on its way asks for nothing.
	CPPUNIT_ASSERT(Expand(tree, "var3").list.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} -?\n"
		"text = {...} +?\nbstring = {...} +?\n"), Describe(tree));

	requests = Children(tree, "var3", kCircleChildren);
	CPPUNIT_ASSERT_EQUAL(std::string("var3.public var3.private"),
		Join(requests.list));
	// Still waiting for the members of the access groups.
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} -?\n"
		"  Shape = {...} +?\ntext = {...} +?\nbstring = {...} +?\n"),
		Describe(tree));
	CPPUNIT_ASSERT(Children(tree, "var3.public", kCirclePublic).list.empty());
	CPPUNIT_ASSERT(Children(tree, "var3.private",
		kCirclePrivate).list.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} -\n"
		"  Shape = {...} +?\n  fRadius = 2.5\n  fCenter = {...} +?\n"
		"text = {...} +?\nbstring = {...} +?\n"), Describe(tree));

	CPPUNIT_ASSERT_EQUAL(std::string("var3.Shape"),
		Join(Expand(tree, "var3.Shape").list));
	CPPUNIT_ASSERT_EQUAL(std::string("var3.Shape.public var3.Shape.protected"),
		Join(Children(tree, "var3.Shape", kCircleShape).list));
	Children(tree, "var3.Shape.public", kShapePublic);
	Children(tree, "var3.Shape.protected", kShapeProtected);
	CPPUNIT_ASSERT_EQUAL(std::string("var3.private.fCenter"),
		Join(Expand(tree, "var3.private.fCenter").list));
	CPPUNIT_ASSERT_EQUAL(std::string("var3.private.fCenter.public"),
		Join(Children(tree, "var3.private.fCenter", kCenterChildren).list));
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} -\n"
		"  Shape = {...} -\n"
		"    fName = 0x601e61 \"circle\" +?\n"
		"    fId = 7\n"
		"  fRadius = 2.5\n"
		"  fCenter = {...} -?\n"
		"text = {...} +?\nbstring = {...} +?\n"), Describe(tree));

	std::vector<Variable> rows = tree.Rows();
	CPPUNIT_ASSERT_EQUAL(std::string("var3.Shape.protected.fId"),
		rows[3].object);
	CPPUNIT_ASSERT_EQUAL(std::string("int"), rows[3].type);
	CPPUNIT_ASSERT_EQUAL(2, rows[3].depth);
	CPPUNIT_ASSERT_EQUAL(std::string("Circle"), rows[0].type);

	// std::string and BString without pretty printers: their members.
	CPPUNIT_ASSERT_EQUAL(std::string("var7.public var7.private"),
		Join(Children(tree, "var7", kTextChildren).list));
	CPPUNIT_ASSERT_EQUAL(std::string("var8.private"),
		Join(Children(tree, "var8", kBStringChildren).list));

	// Collapsing asks gdb for nothing and keeps the members.
	requests = Expand(tree, "var3", false);
	CPPUNIT_ASSERT(requests.list.empty() && requests.remove.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("circle = {...} +\n"
		"  Shape = {...} -\n"
		"    fName = 0x601e61 \"circle\" +?\n"
		"    fId = 7\n"
		"  fRadius = 2.5\n"
		"  fCenter = {...} -?\n"
		"text = {...} +?\nbstring = {...} +?\n"), Describe(tree));
	CPPUNIT_ASSERT(Expand(tree, "var3").list.empty());
}


void
VariableTreeTest::TestArraysAndPointers()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	CreateRoots(tree, { Local("shape", "Shape *", "0x7f0004083900"),
		Local("numbers", "int [3]") }, { kCreateShape, kCreateNumbers });

	CPPUNIT_ASSERT_EQUAL(std::string("var6"), Join(Expand(tree,
		"var6").list));
	CPPUNIT_ASSERT(Children(tree, "var6", kNumbersChildren).list.empty());
	// A pointer to an object shows the object's members.
	Expand(tree, "var4");
	CPPUNIT_ASSERT_EQUAL(std::string("var4.public var4.protected"),
		Join(Children(tree, "var4", kShapePointerChildren).list));
	Children(tree, "var4.public", kShapePointerPublic);
	Children(tree, "var4.protected", kShapePointerProtected);
	CPPUNIT_ASSERT_EQUAL(std::string("shape = 0x7f0004083900 -\n"
		"  fName = 0x601e61 \"circle\" +?\n  fId = 7\n"
		"numbers = [3] -\n  [0] = 5\n  [1] = 6\n  [2] = 7\n"),
		Describe(tree));

	CPPUNIT_ASSERT(Update(tree, kNumbersChanged).list.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("shape = 0x7f0004083900 -\n"
		"  fName = 0x601e61 \"circle\" +?\n  fId = 7\n"
		"numbers = [3] -\n  [0] = 5\n  [1] = 66\n  [2] = 7\n"),
		Describe(tree));
	CPPUNIT_ASSERT(Children(tree, "var4.public.fName", kNoChildren)
		.list.empty());
}


// A value that changes between stops is updated in place: what the user
// expanded stays expanded.
void
VariableTreeTest::TestUpdatesKeepExpansion()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	CreateRoots(tree, { Local("point", "Point"),
		Local("pointer", "Point *", "0x7f0004083c14"),
		Local("area", "int", "115125334") },
		{ kCreatePoint, kCreatePointer, kCreateArea });
	Expand(tree, "var1");
	Children(tree, "var1", kPointChildren);
	Children(tree, "var1.public", kPointPublic);
	Expand(tree, "var2");
	Children(tree, "var2", kPointerChildren);
	Children(tree, "var2.public", kPointerPublic);
	const std::string before = "point = {...} -\n  x = 1\n  y = 2\n"
		"pointer = 0x7f0004083c14 -\n  x = 1\n  y = 2\n"
		"area = 115125334\n";
	CPPUNIT_ASSERT_EQUAL(before, Describe(tree));

	requests = Update(tree, kPointChanged);
	CPPUNIT_ASSERT(requests.create.empty() && requests.list.empty()
		&& requests.remove.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("point = {...} -\n  x = 11\n  y = 2\n"
		"pointer = 0x7f0004083c14 -\n  x = 11\n  y = 2\n"
		"area = 115125334\n"), Describe(tree));

	// The same locals at the next stop: nothing to create or delete.
	tree.SetLocals({ Local("point", "Point"),
		Local("pointer", "Point *", "0x7f0004083c14"),
		Local("area", "int", "115125334") }, requests);
	CPPUNIT_ASSERT(requests.create.empty() && requests.remove.empty());
	CPPUNIT_ASSERT_EQUAL(std::string("var1 var2 var5"),
		Join(tree.RootObjects()));
}


void
VariableTreeTest::TestLocalsComeAndGo()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	CreateRoots(tree, { Local("point", "Point"),
		Local("area", "int", "115125334") }, { kCreatePoint, kCreateArea });

	// A local that left its block is deleted, a new one created; the
	// rows follow the order of the listed locals.
	requests = VarRequests();
	tree.SetLocals({ Local("i", "int", "0"), Local("point", "Point") },
		requests);
	CPPUNIT_ASSERT_EQUAL(std::string("i"), JoinCreates(requests));
	CPPUNIT_ASSERT_EQUAL(std::string("var5"), Join(requests.remove));
	CPPUNIT_ASSERT_EQUAL(std::string("point = {...} +?\n"), Describe(tree));

	// A local of the same name but another type is another variable; one
	// still being created is not created twice.
	VarRequests more;
	tree.SetLocals({ Local("i", "int", "0"), Local("point", "Rect") }, more);
	CPPUNIT_ASSERT_EQUAL(std::string("point"), JoinCreates(more));
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), Join(more.remove));

	// A reply for a root that is gone deletes the object it made (a
	// recorded reply stands in for the one of "i").
	VarRequests none;
	tree.SetLocals({}, none);
	CPPUNIT_ASSERT(none.create.empty() && none.remove.empty());
	VarRequests late;
	tree.RootCreated(requests.create[0].first, Created(kCreateArea, "i"),
		late);
	CPPUNIT_ASSERT_EQUAL(std::string("var5"), Join(late.remove));
	CPPUNIT_ASSERT(tree.IsEmpty());
}


// Another frame deletes the objects; coming back creates them again and
// expands what was expanded there.
void
VariableTreeTest::TestFramesRememberExpansion()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	CreateRoots(tree, { Local("point", "Point") }, { kCreatePoint });
	Expand(tree, "var1");
	Children(tree, "var1", kPointChildren);
	Children(tree, "var1.public", kPointPublic);

	tree.Reset("Area@2", requests);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), Join(requests.remove));
	CPPUNIT_ASSERT(tree.IsEmpty());
	CPPUNIT_ASSERT_EQUAL(std::string(""), Describe(tree));
	CPPUNIT_ASSERT_EQUAL(std::string("Area@2"), tree.Frame());
	CreateRoots(tree, { Local("rect", "const Rect &") }, { kCreateAreaRect });
	CPPUNIT_ASSERT_EQUAL(std::string("rect = {...} +?\n"), Describe(tree));

	requests = VarRequests();
	tree.Reset("main@1", requests);
	CPPUNIT_ASSERT_EQUAL(std::string("var6"), Join(requests.remove));
	requests = VarRequests();
	tree.SetLocals({ Local("point", "Point") }, requests);
	CPPUNIT_ASSERT_EQUAL(std::string("point"), JoinCreates(requests));
	VarRequests more;
	tree.RootCreated(requests.create[0].first, Created(kCreatePoint,
		"point"), more);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), Join(more.list));
	CPPUNIT_ASSERT_EQUAL(std::string("var1.public"),
		Join(Children(tree, "var1", kPointChildren).list));
	Children(tree, "var1.public", kPointPublic);
	CPPUNIT_ASSERT_EQUAL(std::string("point = {...} -\n  x = 1\n  y = 2\n"),
		Describe(tree));

	// A member expanded before is expanded again when its parent's members
	// arrive.
	tree.Reset("Area@2", requests);
	requests = VarRequests();
	tree.SetLocals({ Local("rect", "const Rect &") }, requests);
	tree.RootCreated(requests.create[0].first, Created(kCreateAreaRect,
		"rect"), more);
	Expand(tree, "var6");
	Children(tree, "var6", kAreaRectChildren);
	Children(tree, "var6.public", kAreaRectPublic);
	Expand(tree, "var6.public.size");
	tree.Reset("main@1", requests);
	tree.Reset("Area@2", requests);
	requests = VarRequests();
	tree.SetLocals({ Local("rect", "const Rect &") }, requests);
	more = VarRequests();
	tree.RootCreated(requests.create[0].first, Created(kCreateAreaRect,
		"rect"), more);
	CPPUNIT_ASSERT_EQUAL(std::string("var6"), Join(more.list));
	Children(tree, "var6", kAreaRectChildren);
	CPPUNIT_ASSERT_EQUAL(std::string("var6.public.size"),
		Join(Children(tree, "var6.public", kAreaRectPublic).list));
}


void
VariableTreeTest::TestScopeAndTypeChanges()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("Area@2", requests);
	CreateRoots(tree, { Local("rect", "const Rect &") }, { kCreateAreaRect });
	Expand(tree, "var6");
	Children(tree, "var6", kAreaRectChildren);
	Children(tree, "var6.public", kAreaRectPublic);

	// An object out of scope is deleted and its local created again.
	requests = Update(tree, kAreaRectOutOfScope);
	CPPUNIT_ASSERT_EQUAL(std::string("var6"), Join(requests.remove));
	CPPUNIT_ASSERT_EQUAL(std::string("rect"), JoinCreates(requests));
	CPPUNIT_ASSERT_EQUAL(std::string(""), Describe(tree));
	VarRequests more;
	tree.RootCreated(requests.create[0].first, Created(kCreateAreaRect,
		"rect"), more);
	CPPUNIT_ASSERT_EQUAL(std::string("var6"), Join(more.list));

	// A changed type drops the members gdb deleted and lists them again
	// when the row is expanded.
	VariableTree typed;
	typed.Reset("main@1", requests);
	CreateRoots(typed, { Local("point", "Point") }, { kCreatePoint });
	Expand(typed, "var1");
	Children(typed, "var1", kPointChildren);
	Children(typed, "var1.public", kPointPublic);
	requests = Update(typed, kTypeChanged);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), Join(requests.list));
	CPPUNIT_ASSERT_EQUAL(std::string("point = {...} -?\n"), Describe(typed));
	CPPUNIT_ASSERT_EQUAL(std::string("Rect"), typed.Rows()[0].type);

	// Changes of objects the tree does not know are ignored.
	CPPUNIT_ASSERT(Update(typed, kNumbersChanged).list.empty());
}


void
VariableTreeTest::TestFailures()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	tree.SetLocals({ Local("broken", "int", "3"), Local("point", "Point") },
		requests);
	CPPUNIT_ASSERT_EQUAL(size_t(2), requests.create.size());
	// The local stays a row with its simple value.
	tree.RootFailed(requests.create[0].first);
	VarRequests more;
	tree.RootCreated(requests.create[1].first, Created(kCreatePoint,
		"point"), more);
	CPPUNIT_ASSERT_EQUAL(std::string("broken = 3\npoint = {...} +?\n"),
		Describe(tree));
	CPPUNIT_ASSERT_EQUAL(std::string(""), tree.Rows()[0].object);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), Join(tree.RootObjects()));

	// Members that cannot be listed: the row shows none.
	Expand(tree, "var1");
	tree.ChildrenFailed("var1");
	CPPUNIT_ASSERT_EQUAL(std::string("broken = 3\npoint = {...} -\n"),
		Describe(tree));

	// Unknown objects are ignored.
	CPPUNIT_ASSERT(Expand(tree, "var99").list.empty());
	CPPUNIT_ASSERT(Children(tree, "var99", kPointChildren).list.empty());
}


// As for watch expressions: a failed root is marked and asked for again;
// the others are left alone.
void
VariableTreeTest::TestRetryFailed()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	tree.SetLocals({ Local("nosuch", ""), Local("point", "") }, requests);
	CPPUNIT_ASSERT_EQUAL(size_t(2), requests.create.size());
	tree.RootFailed(requests.create[0].first);
	VarRequests more;
	tree.RootCreated(requests.create[1].first, Created(kCreatePoint,
		"point"), more);
	CPPUNIT_ASSERT_EQUAL(std::string("nosuch = \npoint = {...} +?\n"),
		Describe(tree));
	CPPUNIT_ASSERT(tree.Rows()[0].failed);
	CPPUNIT_ASSERT(!tree.Rows()[1].failed);

	VarRequests retry;
	tree.RetryFailed(retry);
	CPPUNIT_ASSERT_EQUAL(size_t(1), retry.create.size());
	CPPUNIT_ASSERT_EQUAL(std::string("nosuch"), retry.create[0].second);
	// Pending again: not a row until gdb answers.
	CPPUNIT_ASSERT_EQUAL(std::string("point = {...} +?\n"), Describe(tree));

	VarRequests none;
	tree.RootCreated(retry.create[0].first, Created(kCreateCircle,
		"nosuch"), none);
	CPPUNIT_ASSERT_EQUAL(std::string("nosuch = {...} +?\npoint = {...} +?\n"),
		Describe(tree));
	VarRequests nothing;
	tree.RetryFailed(nothing);
	CPPUNIT_ASSERT(nothing.create.empty());
}


// The elements from to to of an int array object var1, as gdb lists them.
static std::vector<VarObject>
Elements(int32_t from, int32_t to)
{
	std::vector<VarObject> elements;
	for (int32_t i = from; i < to; i++) {
		VarObject element;
		element.name = "var1." + std::to_string(i);
		element.expression = std::to_string(i);
		element.type = "int";
		element.value = std::to_string(i * 10);
		elements.push_back(element);
	}
	return elements;
}


// An array of 250 elements shows 100 at a time, followed by a more row
// until all are shown; a smaller object is listed whole as before.
void
VariableTreeTest::TestPagedChildren()
{
	VariableTree tree;
	VarRequests requests;
	tree.Reset("main@1", requests);
	tree.SetLocals({ Local("numbers", "int [250]") }, requests);
	VarObject array;
	array.name = "var1";
	array.type = "int [250]";
	array.value = "[250]";
	array.childCount = 250;
	VarRequests none;
	tree.RootCreated(requests.create[0].first, array, none);

	VarRequests expand = Expand(tree, "var1");
	CPPUNIT_ASSERT(expand.list.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(1), expand.listRange.size());
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), expand.listRange[0].object);
	CPPUNIT_ASSERT_EQUAL((int32_t)0, expand.listRange[0].from);
	CPPUNIT_ASSERT_EQUAL((int32_t)100, expand.listRange[0].to);

	tree.SetChildren("var1", Elements(0, 100), none, 0);
	std::vector<Variable> rows = tree.Rows();
	CPPUNIT_ASSERT_EQUAL(size_t(102), rows.size());
	CPPUNIT_ASSERT_EQUAL(std::string("[99]"), rows[100].name);
	CPPUNIT_ASSERT(rows[101].more);
	CPPUNIT_ASSERT(rows[101].loaded);
	CPPUNIT_ASSERT_EQUAL(std::string("var1"), rows[101].object);
	CPPUNIT_ASSERT_EQUAL((int32_t)1, rows[101].depth);
	CPPUNIT_ASSERT_EQUAL((int32_t)100, rows[101].shownChildren);
	CPPUNIT_ASSERT_EQUAL((int32_t)250, rows[101].childCount);

	VarRequests more;
	tree.ShowMore("var1", more);
	CPPUNIT_ASSERT_EQUAL(size_t(1), more.listRange.size());
	CPPUNIT_ASSERT_EQUAL((int32_t)100, more.listRange[0].from);
	CPPUNIT_ASSERT_EQUAL((int32_t)200, more.listRange[0].to);
	// Loading: shown as such, and not asked for twice.
	CPPUNIT_ASSERT(!tree.Rows()[101].loaded);
	VarRequests twice;
	tree.ShowMore("var1", twice);
	CPPUNIT_ASSERT(twice.listRange.empty());

	// The next ones follow the first, the last page is short.
	tree.SetChildren("var1", Elements(100, 200), none, 100);
	CPPUNIT_ASSERT_EQUAL(size_t(202), tree.Rows().size());
	CPPUNIT_ASSERT_EQUAL(std::string("[0]"), tree.Rows()[1].name);
	CPPUNIT_ASSERT_EQUAL(std::string("[100]"), tree.Rows()[101].name);
	VarRequests last;
	tree.ShowMore("var1", last);
	CPPUNIT_ASSERT_EQUAL((int32_t)200, last.listRange[0].from);
	CPPUNIT_ASSERT_EQUAL((int32_t)250, last.listRange[0].to);
	tree.SetChildren("var1", Elements(200, 250), none, 200);
	rows = tree.Rows();
	CPPUNIT_ASSERT_EQUAL(size_t(251), rows.size());
	CPPUNIT_ASSERT_EQUAL(std::string("2490"), rows[250].value);
	CPPUNIT_ASSERT(!rows[250].more);
	VarRequests done;
	tree.ShowMore("var1", done);
	CPPUNIT_ASSERT(done.listRange.empty());

	// A collapse and an expansion keep what was fetched.
	CPPUNIT_ASSERT(Expand(tree, "var1", false).listRange.empty());
	CPPUNIT_ASSERT(Expand(tree, "var1").listRange.empty());
	CPPUNIT_ASSERT_EQUAL(size_t(251), tree.Rows().size());
}


CppUnit::Test*
VariableTreeTest::suite()
{
	CppUnit::TestSuite* suite = new CppUnit::TestSuite("VariableTreeTest");
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>("RetryFailed",
		&VariableTreeTest::TestRetryFailed));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"PagedChildren", &VariableTreeTest::TestPagedChildren));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>("ParseReplies",
		&VariableTreeTest::TestParseReplies));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"ClassMembersAndBaseClasses",
		&VariableTreeTest::TestClassMembersAndBaseClasses));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"ArraysAndPointers", &VariableTreeTest::TestArraysAndPointers));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"UpdatesKeepExpansion", &VariableTreeTest::TestUpdatesKeepExpansion));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"LocalsComeAndGo", &VariableTreeTest::TestLocalsComeAndGo));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"FramesRememberExpansion",
		&VariableTreeTest::TestFramesRememberExpansion));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>(
		"ScopeAndTypeChanges", &VariableTreeTest::TestScopeAndTypeChanges));
	suite->addTest(new CppUnit::TestCaller<VariableTreeTest>("Failures",
		&VariableTreeTest::TestFailures));
	return suite;
}
