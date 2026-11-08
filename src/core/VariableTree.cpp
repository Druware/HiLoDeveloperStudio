/*
 * Copyright 2026, HiLo Developer Studio contributors.
 * All rights reserved. Distributed under the terms of the MIT License.
 */


#include "VariableTree.h"

#include <algorithm>
#include <cstdlib>

#include "GdbMi.h"


namespace HiLo {


static int32_t
ToInt(const std::string& text)
{
	return (int32_t)strtol(text.c_str(), nullptr, 10);
}


static VarObject
ObjectFrom(const MiValue& tuple)
{
	VarObject object;
	object.name = tuple.String("name");
	object.expression = tuple.String("exp");
	object.type = tuple.String("type");
	object.value = tuple.String("value");
	object.childCount = ToInt(tuple.String("numchild", "0"));
	return object;
}


static VarChange
ChangeFrom(const MiValue& tuple)
{
	VarChange change;
	change.name = tuple.String("name");
	change.hasValue = tuple.Find("value") != nullptr;
	change.value = tuple.String("value");
	change.inScope = tuple.String("in_scope", "true") == "true";
	change.typeChanged = tuple.String("type_changed") == "true";
	change.newType = tuple.String("new_type");
	change.newChildCount = tuple.Find("new_num_children") != nullptr
		? ToInt(tuple.String("new_num_children")) : -1;
	return change;
}


// An array element's expression is its index.
static bool
IsIndex(const std::string& expression)
{
	if (expression.empty())
		return false;
	for (char c : expression) {
		if (c < '0' || c > '9')
			return false;
	}
	return true;
}


bool
ParseVarCreate(const MiValue& results, VarObject& object)
{
	object = ObjectFrom(results);
	return !object.name.empty();
}


std::vector<VarObject>
ParseVarChildren(const MiValue& results)
{
	std::vector<VarObject> children;
	const MiValue* list = results.Find("children");
	if (list == nullptr)
		return children;

	// child={...},child={...}; plain tuples are taken as well.
	for (const MiResult& child : list->results)
		children.push_back(ObjectFrom(child.value));
	for (const MiValue& child : list->values)
		children.push_back(ObjectFrom(child));
	return children;
}


std::vector<VarChange>
ParseVarUpdate(const MiValue& results)
{
	std::vector<VarChange> changes;
	const MiValue* list = results.Find("changelist");
	if (list == nullptr)
		return changes;

	for (const MiValue& change : list->values)
		changes.push_back(ChangeFrom(change));
	for (const MiResult& change : list->results)
		changes.push_back(ChangeFrom(change.value));
	return changes;
}


bool
IsAccessPseudoChild(const VarObject& object)
{
	return object.type.empty() && (object.expression == "public"
		|| object.expression == "private"
		|| object.expression == "protected");
}


VariableTree::VariableTree()
	:
	fNextId(1)
{
}


void
VariableTree::Reset(const std::string& frame, VarRequests& requests)
{
	for (const std::string& object : RootObjects())
		requests.remove.push_back(object);
	fRoots.clear();
	fNodes.clear();
	fFrame = frame;
}


const std::string&
VariableTree::Frame() const
{
	return fFrame;
}


void
VariableTree::SetLocals(const std::vector<Variable>& locals,
	VarRequests& requests)
{
	std::vector<Root> roots;
	std::vector<bool> used(fRoots.size(), false);
	for (const Variable& local : locals) {
		size_t match = 0;
		while (match < fRoots.size() && (used[match]
				|| fRoots[match].expression != local.name
				|| fRoots[match].type != local.type))
			match++;

		if (match < fRoots.size()) {
			used[match] = true;
			roots.push_back(fRoots[match]);
			roots.back().simpleValue = local.value;
			continue;
		}

		Root root;
		root.expression = local.name;
		root.type = local.type;
		root.simpleValue = local.value;
		_Create(root, requests);
		roots.push_back(root);
	}

	for (size_t i = 0; i < fRoots.size(); i++) {
		if (used[i] || fRoots[i].state != RootState::Created)
			continue;
		requests.remove.push_back(fRoots[i].object);
		_RemoveNode(fRoots[i].object);
	}
	fRoots = roots;
}


void
VariableTree::RootCreated(int32_t id, const VarObject& object,
	VarRequests& requests)
{
	for (Root& root : fRoots) {
		if (root.id != id || root.state != RootState::Pending)
			continue;

		root.object = object.name;
		root.state = RootState::Created;
		Node& node = fNodes[object.name];
		node = Node();
		node.object = object;
		node.object.expression = root.expression;
		if (node.object.childCount > 0
			&& fExpanded.count(fFrame + "\n" + _Path(node)) != 0) {
			node.expanded = true;
			_List(node, requests);
		}
		return;
	}

	// The local is gone: so is the object made for it.
	requests.remove.push_back(object.name);
}


void
VariableTree::RootFailed(int32_t id)
{
	for (Root& root : fRoots) {
		if (root.id == id && root.state == RootState::Pending)
			root.state = RootState::Failed;
	}
}


void
VariableTree::RetryFailed(VarRequests& requests)
{
	for (Root& root : fRoots) {
		if (root.state == RootState::Failed)
			_Create(root, requests);
	}
}


void
VariableTree::SetChildren(const std::string& parent,
	const std::vector<VarObject>& children, VarRequests& requests,
	int32_t from)
{
	auto found = fNodes.find(parent);
	if (found == fNodes.end())
		return;

	Node& node = found->second;
	if (from == 0) {
		_RemoveChildren(node);
		node.listed = 0;
	}
	node.loaded = true;
	node.listing = false;
	node.listed += (int32_t)children.size();
	for (const VarObject& object : children) {
		Node& child = fNodes[object.name];
		child = Node();
		child.object = object;
		child.parent = parent;
		node.children.push_back(object.name);

		// The members of an access group belong to its parent.
		if (IsAccessPseudoChild(object))
			_List(child, requests);
		else if (object.childCount > 0
			&& fExpanded.count(fFrame + "\n" + _Path(child)) != 0) {
			child.expanded = true;
			_List(child, requests);
		}
	}
}


void
VariableTree::ChildrenFailed(const std::string& parent)
{
	auto found = fNodes.find(parent);
	if (found == fNodes.end())
		return;

	_RemoveChildren(found->second);
	found->second.loaded = true;
	found->second.listing = false;
	// No more row for what cannot be listed.
	found->second.listed = found->second.object.childCount;
}


void
VariableTree::ShowMore(const std::string& object, VarRequests& requests)
{
	auto found = fNodes.find(object);
	if (found == fNodes.end() || found->second.listing
		|| !_HasMore(found->second))
		return;

	Node& node = found->second;
	node.listing = true;
	VarRange range;
	range.object = node.object.name;
	range.from = node.listed;
	range.to = std::min(node.listed + kVariableChildPage,
		node.object.childCount);
	requests.listRange.push_back(range);
}


void
VariableTree::SetExpanded(const std::string& object, bool expanded,
	VarRequests& requests)
{
	auto found = fNodes.find(object);
	if (found == fNodes.end())
		return;

	Node& node = found->second;
	node.expanded = expanded;
	const std::string key = fFrame + "\n" + _Path(node);
	if (expanded)
		fExpanded.insert(key);
	else
		fExpanded.erase(key);

	if (expanded && !node.loaded && !node.listing
		&& node.object.childCount > 0)
		_List(node, requests);
}


void
VariableTree::ApplyChanges(const std::vector<VarChange>& changes,
	VarRequests& requests)
{
	for (const VarChange& change : changes) {
		auto found = fNodes.find(change.name);
		if (found == fNodes.end())
			continue;

		Node& node = found->second;
		if (!change.inScope) {
			// A local's object is made again; a member keeps its last
			// value until its local is.
			for (Root& root : fRoots) {
				if (root.state != RootState::Created
					|| root.object != change.name)
					continue;
				requests.remove.push_back(root.object);
				_RemoveNode(root.object);
				root.object.clear();
				_Create(root, requests);
				break;
			}
			continue;
		}

		if (change.hasValue)
			node.object.value = change.value;
		if (change.typeChanged) {
			// gdb deleted the children.
			node.object.type = change.newType;
			if (change.newChildCount >= 0)
				node.object.childCount = change.newChildCount;
			_RemoveChildren(node);
			node.loaded = false;
			node.listing = false;
			node.listed = 0;
			if (node.expanded && node.object.childCount > 0)
				_List(node, requests);
		}
	}
}


std::vector<std::string>
VariableTree::RootObjects() const
{
	std::vector<std::string> objects;
	for (const Root& root : fRoots) {
		if (root.state == RootState::Created)
			objects.push_back(root.object);
	}
	return objects;
}


bool
VariableTree::IsEmpty() const
{
	return fRoots.empty();
}


std::vector<Variable>
VariableTree::Rows() const
{
	std::vector<Variable> rows;
	for (const Root& root : fRoots) {
		if (root.state == RootState::Created) {
			auto found = fNodes.find(root.object);
			if (found != fNodes.end())
				_AddRows(found->second, 0, rows);
		} else if (root.state == RootState::Failed) {
			Variable row;
			row.name = root.expression;
			row.type = root.type;
			row.value = root.simpleValue;
			row.failed = true;
			rows.push_back(row);
		}
	}
	return rows;
}


void
VariableTree::_Create(Root& root, VarRequests& requests)
{
	root.id = fNextId++;
	root.state = RootState::Pending;
	requests.create.push_back(std::make_pair(root.id, root.expression));
}


// All the children, or the first page of them.
void
VariableTree::_List(Node& node, VarRequests& requests)
{
	node.listing = true;
	if (node.object.childCount <= kVariableChildPage) {
		requests.list.push_back(node.object.name);
		return;
	}

	VarRange range;
	range.object = node.object.name;
	range.from = 0;
	range.to = kVariableChildPage;
	requests.listRange.push_back(range);
}


bool
VariableTree::_HasMore(const Node& node) const
{
	return node.loaded && node.listed < node.object.childCount
		&& node.object.childCount > kVariableChildPage;
}


void
VariableTree::_AddMoreRow(const Node& node, int32_t depth,
	std::vector<Variable>& rows) const
{
	if (!_HasMore(node))
		return;

	Variable row;
	row.object = node.object.name;
	row.depth = depth;
	row.more = true;
	row.loaded = !node.listing;
	row.shownChildren = node.listed;
	row.childCount = node.object.childCount;
	rows.push_back(row);
}


void
VariableTree::_RemoveNode(const std::string& name)
{
	auto found = fNodes.find(name);
	if (found == fNodes.end())
		return;

	_RemoveChildren(found->second);
	fNodes.erase(found);
}


void
VariableTree::_RemoveChildren(Node& node)
{
	std::vector<std::string> children;
	children.swap(node.children);
	for (const std::string& child : children)
		_RemoveNode(child);
}


bool
VariableTree::_IsPseudo(const Node& node) const
{
	return IsAccessPseudoChild(node.object);
}


bool
VariableTree::_IsLoaded(const Node& node) const
{
	if (!node.loaded)
		return false;

	for (const std::string& name : node.children) {
		auto found = fNodes.find(name);
		if (found != fNodes.end() && _IsPseudo(found->second)
			&& !found->second.loaded)
			return false;
	}
	return true;
}


// The expressions from the local down to the node, without access groups:
// "circle.Shape.fId".
std::string
VariableTree::_Path(const Node& node) const
{
	std::string path = node.object.expression;
	std::string parent = node.parent;
	while (!parent.empty()) {
		auto found = fNodes.find(parent);
		if (found == fNodes.end())
			break;
		if (!_IsPseudo(found->second))
			path = found->second.object.expression + "." + path;
		parent = found->second.parent;
	}
	return path;
}


void
VariableTree::_AddRows(const Node& node, int32_t depth,
	std::vector<Variable>& rows) const
{
	Variable row;
	row.name = depth > 0 && IsIndex(node.object.expression)
		? "[" + node.object.expression + "]" : node.object.expression;
	row.type = node.object.type;
	row.value = node.object.value;
	row.object = node.object.name;
	row.depth = depth;
	row.expandable = node.object.childCount > 0;
	row.expanded = node.expanded;
	row.loaded = _IsLoaded(node);
	rows.push_back(row);

	for (const std::string& name : node.children) {
		auto found = fNodes.find(name);
		if (found == fNodes.end())
			continue;
		if (!_IsPseudo(found->second)) {
			_AddRows(found->second, depth + 1, rows);
			continue;
		}
		for (const std::string& member : found->second.children) {
			auto memberFound = fNodes.find(member);
			if (memberFound != fNodes.end())
				_AddRows(memberFound->second, depth + 1, rows);
		}
		// The group's members show under the object, and so does the row
		// for more of them.
		_AddMoreRow(found->second, depth + 1, rows);
	}
	_AddMoreRow(node, depth + 1, rows);
}


} // namespace HiLo
