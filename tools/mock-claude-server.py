#!/usr/bin/env python3
# Copyright 2026, HiLo Developer Studio contributors.
# All rights reserved. Distributed under the terms of the MIT License.
#
# A mock of the Anthropic Messages endpoint and of an OpenAI-compatible
# Chat Completions endpoint, for the core tests and for trying the chat in
# HiLo without an API key:
#
#	tools/mock-claude-server.py --fixture FILE [--fixture FILE...]
#		[--port N] [--record DIR] [--status CODE] [--delay SECONDS]
#		[--no-auth]
#
# It listens on 127.0.0.1, port N (0, the default, picks a free one), and
# prints "listening on <port>" to stdout before it serves. Only
# "POST /v1/messages", "POST /v1/chat/completions" and "GET /v1/models" are
# served; anything else gets a 404 with a JSON error body. A Messages
# request without an x-api-key or anthropic-version header gets a 401 with
# an authentication_error body, and a Chat Completions or models request
# without an Authorization header a 401 with OpenAI's error body, unless
# --no-auth is given (as for a local server). GET /v1/models lists the
# models "mock-model" and "mock-model-mini". A Messages or Chat Completions
# request is answered with a fixture, so the fixtures must be of the
# protocol the client speaks. The n-th request gets the n-th
# fixture, and the last fixture repeats. With status 200 (the default) the
# fixture is an event stream: its events, separated by blank lines, are
# written one by one, each followed by a blank line, with SECONDS (default
# 0.02) between them, and the connection is closed at the end. With any
# other status the fixture is sent as a JSON body. --record writes each
# request's body to DIR/request-<n>.json and its headers, API key
# included, to DIR/headers-<n>.txt. Each request is logged to stderr in one
# line. Python 3.7 or later, standard library only.

import argparse
import http.server
import json
import os
import sys
import threading
import time


def log(text):
	sys.stderr.write("mock-claude-server: " + text + "\n")
	sys.stderr.flush()


def error_body(kind, message):
	return json.dumps({"type": "error",
		"error": {"type": kind, "message": message}}).encode("utf-8")


def openai_error_body(kind, message):
	return json.dumps({"error": {"message": message, "type": kind,
		"code": None}}).encode("utf-8")


MODELS = {"object": "list", "data": [
	{"id": "mock-model", "object": "model", "owned_by": "mock"},
	{"id": "mock-model-mini", "object": "model", "owned_by": "mock"}]}


def split_events(text):
	"""Splits an event stream fixture at blank lines."""
	events = []
	lines = []
	for line in text.replace("\r\n", "\n").split("\n"):
		if line.strip() == "":
			if lines:
				events.append("\n".join(lines))
			lines = []
		else:
			lines.append(line)
	if lines:
		events.append("\n".join(lines))
	return events


class MockState:
	"""What the request handlers share: the options and a request count."""

	def __init__(self, fixtures, record, status, delay, no_auth):
		self.fixtures = fixtures
		self.record = record
		self.status = status
		self.delay = delay
		self.no_auth = no_auth
		self.lock = threading.Lock()
		self.count = 0

	def next_request(self):
		with self.lock:
			self.count += 1
			return self.count

	def fixture(self, number):
		return self.fixtures[min(number, len(self.fixtures)) - 1]


class Handler(http.server.BaseHTTPRequestHandler):
	protocol_version = "HTTP/1.1"
	server_version = "MockClaude/1.0"

	def handle(self):
		try:
			super().handle()
		except ConnectionError as error:
			log("%s \"%s\" disconnected: %s" % (self.address_string(),
				getattr(self, "requestline", ""), error))

	def finish(self):
		try:
			super().finish()
		except ConnectionError:
			pass

	def log_request(self, code="-", size="-"):
		# Each request is logged once, by _log().
		pass

	def log_message(self, format, *args):
		log("%s %s" % (self.address_string(), format % args))

	def _log(self, status, detail=""):
		log("%s \"%s %s\" %d%s" % (self.address_string(), self.command,
			self.path, status, detail))

	def _read_body(self):
		"""The request body, or None when a response was already sent."""
		length = self.headers.get("Content-Length")
		if length is None:
			self._send_json(411, error_body("invalid_request_error",
				"Content-Length is required"))
			return None
		try:
			length = int(length)
			if length < 0:
				raise ValueError(length)
		except ValueError:
			self._send_json(400, error_body("invalid_request_error",
				"invalid Content-Length"))
			return None
		body = self.rfile.read(length)
		if len(body) < length:
			raise ConnectionResetError("the request body was cut short")
		return body

	def _send_json(self, status, body, detail=""):
		self.close_connection = True
		self.send_response(status)
		self.send_header("Content-Type", "application/json")
		self.send_header("Content-Length", str(len(body)))
		self.send_header("Connection", "close")
		self.end_headers()
		if self.command != "HEAD":
			self.wfile.write(body)
			self.wfile.flush()
		self._log(status, detail)

	def _send_events(self, fixture, detail):
		self.close_connection = True
		self.send_response(200)
		self.send_header("Content-Type", "text/event-stream")
		self.send_header("Cache-Control", "no-cache")
		self.send_header("Connection", "close")
		self.end_headers()
		events = split_events(fixture.decode("utf-8"))
		for index, event in enumerate(events):
			if index > 0:
				time.sleep(self.server.state.delay)
			self.wfile.write((event + "\n\n").encode("utf-8"))
			self.wfile.flush()
		self._log(200, detail + ", %d events" % len(events))

	def _not_found(self):
		if self.headers.get("Content-Length") is not None:
			if self._read_body() is None:
				return
		self._send_json(404, error_body("not_found_error",
			"Not found: %s %s" % (self.command, self.path)))

	def _record(self, number, body):
		state = self.server.state
		if state.record is None:
			return
		if body is not None:
			path = os.path.join(state.record, "request-%d.json" % number)
			with open(path, "wb") as file:
				file.write(body)
		path = os.path.join(state.record, "headers-%d.txt" % number)
		with open(path, "w") as file:
			for name, value in self.headers.items():
				file.write("%s: %s\n" % (name, value))

	def _openai_authorized(self, number):
		"""False, after the 401 was sent, without an Authorization header."""
		if self.server.state.no_auth or self.headers.get("authorization"):
			return True
		self._send_json(401, openai_error_body("invalid_request_error",
			"missing Authorization header"), ", request %d" % number)
		return False

	def do_GET(self):
		if self.path.split("?", 1)[0] != "/v1/models":
			self._not_found()
			return
		number = self.server.state.next_request()
		self._record(number, None)
		if self._openai_authorized(number):
			self._send_json(200, json.dumps(MODELS).encode("utf-8"),
				", request %d" % number)

	def do_POST(self):
		path = self.path.split("?", 1)[0]
		if path not in ("/v1/messages", "/v1/chat/completions"):
			self._not_found()
			return
		body = self._read_body()
		if body is None:
			return

		state = self.server.state
		number = state.next_request()
		self._record(number, body)

		if path == "/v1/chat/completions":
			if not self._openai_authorized(number):
				return
		else:
			for header in ("x-api-key", "anthropic-version"):
				if not self.headers.get(header):
					self._send_json(401, error_body("authentication_error",
						"missing %s header" % header),
						", request %d" % number)
					return

		name, fixture = state.fixture(number)
		detail = ", request %d, %s" % (number, os.path.basename(name))
		if state.status != 200:
			self._send_json(state.status, fixture, detail)
		else:
			self._send_events(fixture, detail)

	do_HEAD = _not_found
	do_OPTIONS = _not_found
	do_PUT = _not_found
	do_PATCH = _not_found
	do_DELETE = _not_found


def parse_arguments():
	parser = argparse.ArgumentParser(
		description="A mock of the Anthropic Messages endpoint "
			"(POST /v1/messages) and of an OpenAI-compatible endpoint "
			"(POST /v1/chat/completions, GET /v1/models) that answers "
			"with fixtures.")
	parser.add_argument("--port", type=int, default=0,
		help="the port to listen on, 0 for any free port (default 0)")
	parser.add_argument("--fixture", action="append", required=True,
		metavar="PATH",
		help="a response, repeatable: the n-th request gets the n-th "
			"fixture, and the last one repeats")
	parser.add_argument("--record", metavar="DIR",
		help="write each request's body to DIR/request-N.json and its "
			"headers to DIR/headers-N.txt")
	parser.add_argument("--status", type=int, default=200,
		help="the HTTP status (default 200); any other status sends the "
			"fixture as a JSON body")
	parser.add_argument("--delay", type=float, default=0.02,
		metavar="SECONDS",
		help="the pause between two events (default 0.02)")
	parser.add_argument("--no-auth", action="store_true",
		help="serve Chat Completions and models requests without an "
			"Authorization header, as a local server does")
	arguments = parser.parse_args()
	if arguments.port < 0 or arguments.port > 65535:
		parser.error("--port must be between 0 and 65535")
	if arguments.status < 100 or arguments.status > 599:
		parser.error("--status must be between 100 and 599")
	if arguments.delay < 0:
		parser.error("--delay must not be negative")

	fixtures = []
	for path in arguments.fixture:
		try:
			with open(path, "rb") as file:
				fixtures.append((path, file.read()))
		except OSError as error:
			parser.error("cannot read the fixture %s: %s"
				% (path, error.strerror))
	arguments.fixtures = fixtures
	return arguments


def main():
	arguments = parse_arguments()
	if arguments.record is not None:
		os.makedirs(arguments.record, exist_ok=True)

	server = http.server.ThreadingHTTPServer(("127.0.0.1", arguments.port),
		Handler)
	server.daemon_threads = True
	server.state = MockState(arguments.fixtures, arguments.record,
		arguments.status, arguments.delay, arguments.no_auth)
	print("listening on %d" % server.server_address[1], flush=True)
	try:
		server.serve_forever()
	except KeyboardInterrupt:
		pass
	finally:
		server.server_close()
	return 0


if __name__ == "__main__":
	sys.exit(main())
