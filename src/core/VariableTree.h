/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */
#ifndef VARIABLE_TREE_H
#define VARIABLE_TREE_H


#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>


namespace HiLo {


struct MiValue;


// The children of an object with more than this many are fetched this many
// at a time, so that a large array neither makes gdb list all of it nor
// fills the pane with all of it.
const int32_t kVariableChildPage = 100;


// A row of the Variables pane: a local of the selected frame or, below it,
// a member, base class or element, in display order.
struct Variable {
	std::string		name;
	std::string		type;
	std::string		value;
	// The gdb variable object behind the row; empty when there is none.
	std::string		object;
	// 0 for a local, 1 for its members, and so on.
	int32_t			depth = 0;
	// The row has members to show.
	bool			expandable = false;
	bool			expanded = false;
	// The members are known (and follow the row when expanded).
	bool			loaded = false;
	// A root whose object gdb could not make: a local with its simple
	// value, or a watch expression it cannot evaluate at this stop.
	bool			failed = false;
	// The row after the children fetched so far of an object that has
	// more: object is that object (for VariableTree::ShowMore()), name,
	// type and value are empty, loaded is false while the next ones are
	// being fetched.
	bool			more = false;
	// A more row: the children shown and the object's number of children.
	int32_t			shownChildren = 0;
	int32_t			childCount = 0;
};


// A gdb variable object as -var-create and -var-list-children report it.
struct VarObject {
	// gdb's name of the object: var1, var1.public.x.
	std::string		name;
	// What it shows: the expression of a local, a member, a base class, an
	// array index, or one of the pseudo-children public, private and
	// protected, by which gdb groups the members of a C++ class or struct.
	std::string		expression;
	std::string		type;
	std::string		value;
	int32_t			childCount = 0;
};


// One entry of the change list of -var-update.
struct VarChange {
	std::string		name;
	bool			hasValue = false;
	std::string		value;
	// in_scope="false" or "invalid": the object no longer stands for a
	// value of the program.
	bool			inScope = true;
	bool			typeChanged = false;
	std::string		newType;
	// new_num_children, or -1 when the entry has none.
	int32_t			newChildCount = -1;
};


// The replies of -var-create, -var-list-children and -var-update. The
// expression of a created object is not in the reply and stays empty.
bool			ParseVarCreate(const MiValue& results, VarObject& object);
std::vector<VarObject> ParseVarChildren(const MiValue& results);
std::vector<VarChange> ParseVarUpdate(const MiValue& results);
// public, private or protected: a child of a C++ object that only groups
// members, with no type or value of its own.
bool			IsAccessPseudoChild(const VarObject& object);


// Children of an object from index from up to, not including, to.
struct VarRange {
	std::string		object;
	int32_t			from = 0;
	int32_t			to = 0;
};


// What the tree needs from gdb next.
struct VarRequests {
	// Roots to create: the tree's id of the root and its expression.
	std::vector<std::pair<int32_t, std::string>> create;
	// Objects whose children to list, all of them.
	std::vector<std::string> list;
	// Objects with more than kVariableChildPage children: the next ones to
	// list.
	std::vector<VarRange> listRange;
	// Objects to delete (with their children).
	std::vector<std::string> remove;
};


// The variable objects of the selected frame's locals and the members
// fetched so far. A second tree holds the watch expressions, which are
// given to SetLocals() as locals without a type.
//
// Members are fetched when a row is expanded, of an object with more than
// kVariableChildPage the first that many; a more row then asks for the
// next ones (ShowMore()). The pseudo-children public,
// private and protected are fetched with their parent and left out of the
// rows: their members show directly under the object, as in Xcode, while
// base classes stay rows of their own, as gdb reports them.
//
// What the user expanded is remembered for each frame (by the path of
// expressions from the local), so it is fetched and expanded again when the
// same frame's locals are created again, after stepping into a function and
// back for example.
class VariableTree {
public:
								VariableTree();

			// Starts over for the locals of another frame (or none, with an
			// empty one); the objects to delete go into requests. What was
			// expanded is still remembered.
			void				Reset(const std::string& frame,
									VarRequests& requests);
			const std::string&	Frame() const;

			// Matches the frame's locals (name, type and the simple value
			// of -stack-list-variables) with the roots: new ones are
			// created, those no longer listed deleted.
			void				SetLocals(const std::vector<Variable>& locals,
									VarRequests& requests);

			// gdb made the object of root id (VarRequests::create); a row
			// expanded before in this frame asks for its members again.
			// An object for a local that is gone is to be deleted.
			void				RootCreated(int32_t id,
									const VarObject& object,
									VarRequests& requests);
			// The local stays a row with its simple value, not expandable,
			// marked as failed.
			void				RootFailed(int32_t id);
			// Asks again for the objects of the roots that failed: a watch
			// expression may be valid at the next stop in the same frame.
			void				RetryFailed(VarRequests& requests);

			// The members gdb listed for parent (VarRequests::list, or
			// listRange from from), in place of any before, or after them
			// when from is not 0; access groups and rows expanded before
			// ask for their own members.
			void				SetChildren(const std::string& parent,
									const std::vector<VarObject>& children,
									VarRequests& requests, int32_t from = 0);
			// The user asked for the next children of the object, from its
			// more row; nothing while they are being fetched.
			void				ShowMore(const std::string& object,
									VarRequests& requests);
			// The object shows no members.
			void				ChildrenFailed(const std::string& parent);

			// The user expanded or collapsed the object's row.
			void				SetExpanded(const std::string& object,
									bool expanded, VarRequests& requests);

			// The reply of -var-update: new values, types and member
			// counts; a local's object that went out of scope is made
			// again.
			void				ApplyChanges(
									const std::vector<VarChange>& changes,
									VarRequests& requests);

			// The roots' objects, for deleting them all.
			std::vector<std::string> RootObjects() const;
			bool				IsEmpty() const;

			// The rows of the Variables pane in display order: each local
			// followed by its expanded members, without access groups.
			std::vector<Variable> Rows() const;

private:
			enum class RootState {
				Pending,
				Created,
				Failed
			};

			struct Root {
				int32_t			id = 0;
				std::string		expression;
				// As -stack-list-variables listed it.
				std::string		type;
				std::string		simpleValue;
				std::string		object;
				RootState		state = RootState::Pending;
			};

			struct Node {
				VarObject		object;
				std::string		parent;
				std::vector<std::string> children;
				bool			loaded = false;
				bool			listing = false;
				bool			expanded = false;
				// The children fetched, of a paged object the next one's
				// index.
				int32_t			listed = 0;
			};

			void				_Create(Root& root, VarRequests& requests);
			void				_List(Node& node, VarRequests& requests);
			bool				_HasMore(const Node& node) const;
			void				_AddMoreRow(const Node& node, int32_t depth,
									std::vector<Variable>& rows) const;
			void				_RemoveNode(const std::string& name);
			void				_RemoveChildren(Node& node);
			bool				_IsPseudo(const Node& node) const;
			bool				_IsLoaded(const Node& node) const;
			std::string			_Path(const Node& node) const;
			void				_AddRows(const Node& node, int32_t depth,
									std::vector<Variable>& rows) const;

			std::string			fFrame;
			int32_t				fNextId;
			std::vector<Root>	fRoots;
			std::map<std::string, Node> fNodes;
			// Frame, a newline and the path of every expanded row.
			std::set<std::string> fExpanded;
};


} // namespace HiLo


#endif // VARIABLE_TREE_H
