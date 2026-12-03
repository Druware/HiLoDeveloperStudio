#!/usr/bin/env python3
# Copyright 2026, HiLo Developer Studio contributors.
# All rights reserved. Distributed under the terms of the MIT License.
#
# A mock language server for the core tests of HiLo's LSP client:
#
#	tools/mock-lsp-server.py [--record FILE] [--encoding utf-8|utf-16]
#		[--sync full|none] [--fail-initialize] [--stderr-lines N]
#
# It speaks the Language Server Protocol on stdin and stdout, each message
# framed with a Content-Length header, and logs to stderr. --record appends
# every message it reads to FILE, one JSON text per line. --stderr-lines
# writes N lines to stderr before it reads anything (a server's chatty log,
# which must not get in the way of the protocol).
#
# "initialize" is answered with the server name "mock-lsp", the position
# encoding of --encoding (none when it is not given: UTF-16), full
# document synchronization with openClose and save (or none with
# --sync none), semantic tokens (full with delta; legend "function",
# "variable", "keyword" and "declaration") and hover, or with an error with
# --fail-initialize. After "initialized" it sends a window/logMessage
# "mock-lsp ready".
#
# didOpen and didChange publish one diagnostic per line containing
# "ERROR" (severity 1, code 42, source "mock-lsp", the range of the word in
# the position encoding), with the document's version; didClose publishes
# none. semanticTokens/full gives each "main" as a function declaration.
# "shutdown" is answered with null and "exit" ends the server, with status 0
# after a shutdown and 1 otherwise.
#
# Methods for the tests: "mock/echo" answers its params; "mock/never"
# never answers, unless it is cancelled ($/cancelRequest), which answers it
# with RequestCancelled; "mock/exit" exits at once with params.code;
# "mock/notify" sends the notification "mock/notification" with its params,
# then answers null; "mock/big" answers a string of params.size "x";
# "mock/stderr" writes params.lines lines to stderr and answers null;
# "mock/garbage" writes bytes that are not the protocol; "mock/request"
# sends the client the request params.method with params.params and
# answers with the client's answer, {"result": ...} or {"error": ...}.
# Other requests get MethodNotFound. Python 3.7 or later, standard library
# only.

import argparse
import json
import sys


TOKEN_TYPES = ["function", "variable", "keyword"]
TOKEN_MODIFIERS = ["declaration"]


def log(text):
	sys.stderr.write("mock-lsp-server: " + text + "\n")
	sys.stderr.flush()


def read_message(stream):
	"""Reads one framed message; None at the end of the input."""
	length = None
	while True:
		line = stream.readline()
		if not line:
			return None
		line = line.rstrip(b"\r\n")
		if not line:
			break
		name, _, value = line.partition(b":")
		if name.strip().lower() == b"content-length":
			length = int(value.strip())
	if length is None:
		log("a message without Content-Length")
		return None
	body = stream.read(length)
	if len(body) < length:
		return None
	return json.loads(body.decode("utf-8"))


class Server:
	def __init__(self, options):
		self.options = options
		self.output = sys.stdout.buffer
		self.record = open(options.record, "a") if options.record else None
		self.shutdown = False
		self.never = set()
		self.next_id = 1
		# Requests to the client: their ID to the ID of the request of the
		# client that is answered with the answer.
		self.forwarded = {}

	def send(self, message):
		message["jsonrpc"] = "2.0"
		body = json.dumps(message).encode("utf-8")
		self.output.write(b"Content-Length: " + str(len(body)).encode()
			+ b"\r\n\r\n" + body)
		self.output.flush()

	def answer(self, id, result):
		self.send({"id": id, "result": result})

	def fail(self, id, code, message):
		self.send({"id": id, "error": {"code": code, "message": message}})

	def notify(self, method, params):
		self.send({"method": method, "params": params})

	def character(self, text):
		if self.options.encoding == "utf-8":
			return len(text.encode("utf-8"))
		return len(text.encode("utf-16-le")) // 2

	def publish(self, uri, version, text):
		diagnostics = []
		for number, line in enumerate(text.split("\n")):
			column = line.find("ERROR")
			if column < 0:
				continue
			start = self.character(line[:column])
			diagnostics.append({
				"range": {
					"start": {"line": number, "character": start},
					"end": {"line": number, "character": start + 5}},
				"severity": 1, "code": 42, "source": "mock-lsp",
				"message": "found ERROR"})
		params = {"uri": uri, "diagnostics": diagnostics}
		if version is not None:
			params["version"] = version
		self.notify("textDocument/publishDiagnostics", params)

	def tokens(self, text):
		data = []
		previous_line = 0
		previous_start = 0
		for number, line in enumerate(text.split("\n")):
			column = line.find("main")
			while column >= 0:
				start = self.character(line[:column])
				delta_line = number - previous_line
				delta_start = start - previous_start if delta_line == 0 \
					else start
				data += [delta_line, delta_start, 4, 0, 1]
				previous_line = number
				previous_start = start
				column = line.find("main", column + 4)
		return data

	def run(self):
		documents = {}
		stream = sys.stdin.buffer
		while True:
			message = read_message(stream)
			if message is None:
				log("end of input")
				return 1
			if self.record:
				self.record.write(json.dumps(message) + "\n")
				self.record.flush()

			method = message.get("method")
			id = message.get("id")
			params = message.get("params")
			if method is None:
				# The client's answer to a request of the server.
				original = self.forwarded.pop(id, None)
				if original is not None:
					answer = {}
					if "error" in message:
						answer["error"] = message["error"]
					else:
						answer["result"] = message.get("result")
					self.answer(original, answer)
				continue

			if method == "initialize":
				if self.options.fail_initialize:
					self.fail(id, -32603, "mock-lsp refuses to start")
					continue
				capabilities = {
					"semanticTokensProvider": {
						"legend": {"tokenTypes": TOKEN_TYPES,
							"tokenModifiers": TOKEN_MODIFIERS},
						"full": {"delta": True}, "range": False},
					"hoverProvider": True}
				if self.options.sync == "full":
					capabilities["textDocumentSync"] = {"openClose": True,
						"change": 1, "save": {"includeText": False}}
				if self.options.encoding:
					capabilities["positionEncoding"] = self.options.encoding
				self.answer(id, {"capabilities": capabilities,
					"serverInfo": {"name": "mock-lsp", "version": "1.0"}})
			elif method == "initialized":
				self.notify("window/logMessage",
					{"type": 3, "message": "mock-lsp ready"})
			elif method == "shutdown":
				self.shutdown = True
				self.answer(id, None)
			elif method == "exit":
				return 0 if self.shutdown else 1
			elif method == "textDocument/didOpen":
				document = params["textDocument"]
				documents[document["uri"]] = document["text"]
				self.publish(document["uri"], document.get("version"),
					document["text"])
			elif method == "textDocument/didChange":
				document = params["textDocument"]
				text = params["contentChanges"][-1]["text"]
				documents[document["uri"]] = text
				self.publish(document["uri"], document.get("version"), text)
			elif method == "textDocument/didClose":
				uri = params["textDocument"]["uri"]
				documents.pop(uri, None)
				self.notify("textDocument/publishDiagnostics",
					{"uri": uri, "diagnostics": []})
			elif method == "textDocument/semanticTokens/full":
				uri = params["textDocument"]["uri"]
				if uri not in documents:
					self.fail(id, -32602, "unknown document " + uri)
				else:
					self.answer(id, {"resultId": "1",
						"data": self.tokens(documents[uri])})
			elif method == "$/cancelRequest":
				if params["id"] in self.never:
					self.never.discard(params["id"])
					self.fail(params["id"], -32800, "cancelled")
			elif method == "mock/echo":
				self.answer(id, params)
			elif method == "mock/never":
				self.never.add(id)
			elif method == "mock/exit":
				return params["code"]
			elif method == "mock/notify":
				self.notify("mock/notification", params)
				self.answer(id, None)
			elif method == "mock/big":
				self.answer(id, "x" * params["size"])
			elif method == "mock/stderr":
				for number in range(params["lines"]):
					log("noise line %d %s" % (number, "-" * 60))
				self.answer(id, None)
			elif method == "mock/garbage":
				self.output.write(b"this is not the protocol\r\n\r\n")
				self.output.flush()
			elif method == "mock/request":
				request_id = "server-%d" % self.next_id
				self.next_id += 1
				self.forwarded[request_id] = id
				self.send({"id": request_id, "method": params["method"],
					"params": params.get("params")})
			elif id is not None:
				self.fail(id, -32601, "method not found: " + method)


def main():
	parser = argparse.ArgumentParser(description="A mock language server.")
	parser.add_argument("--record")
	parser.add_argument("--encoding", choices=["utf-8", "utf-16"])
	parser.add_argument("--sync", choices=["full", "none"], default="full")
	parser.add_argument("--fail-initialize", action="store_true")
	parser.add_argument("--stderr-lines", type=int, default=0)
	# Unknown arguments are ignored, so that the mock can stand in for a
	# server of the catalog started with that server's arguments.
	options, _ = parser.parse_known_args()
	for number in range(options.stderr_lines):
		log("startup noise %d %s" % (number, "-" * 60))
	sys.exit(Server(options).run())


if __name__ == "__main__":
	main()
