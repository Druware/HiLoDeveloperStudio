# Plan: GitHub Copilot model support through ChatEndpoint

## Purpose and scope

This document describes how to offer GitHub-hosted models in HiLo's existing
`ChatEndpoint` configuration without introducing a second chat transport.

There is an important distinction: the current **GitHub Models** preset uses
GitHub's documented model-inference API. It is not a connection to GitHub
Copilot's private or internal service, and a Copilot subscription should not be
assumed to grant access to GitHub Models. Use the supported GitHub Models API
and its currently documented credentials, permissions, model catalogue and
usage rules. Do not reverse-engineer or call Copilot internal endpoints, reuse
Copilot client credentials, or implement an undocumented token exchange.

## Current baseline

The existing endpoint implementation already provides most of the integration:

- `ChatEndpointPresets()` defines **GitHub Models** at
  `https://models.github.ai/inference`, with Bearer authentication, the
  `GITHUB_TOKEN` environment-variable fallback, and `openai/gpt-4.1` as an
  example model.
- `ChatEndpoint` stores a base URL, authentication choice, key-variable name,
  model IDs, additional headers, query options and token-limit settings.
- The endpoint editor accepts model IDs directly or can fetch them with
  `GET <base URL>/models`. The fetched list is editable.
- Chat Completions requests use the shared OpenAI-compatible transport,
  streaming parser and tool conversion. The same application-side tools and
  Plan, Ask, Allow and Auto policies are used for configured endpoints.
- Endpoint settings are serialized separately from credentials. Endpoint keys
  are held in the key store or read from the configured environment variable;
  they are not part of the endpoint JSON.

Consequently, a user can already try an eligible GitHub Models model by
selecting the preset, providing a token accepted by the current GitHub Models
API, and choosing a model ID that is available to their account. The existing
preset is a starting point, not a promise that every model ID, token, or API
feature works for every account.

## Implementation plan

### 1. Confirm the supported GitHub API contract

Before changing code, check GitHub's current official GitHub Models
 documentation for the inference URL, supported authentication and required
permissions, model ID format, model-list behavior, request/streaming format,
rate and usage limits, and any preview or access restrictions. Record the date
and source in release notes when the implementation is tested. Do not infer
availability from the user's Copilot plan; report service-side authorization
and availability errors clearly.

### 2. Keep the existing endpoint as the first integration path

Prefer configuration and documentation over provider-specific code when the
service supports the existing contract:

1. Keep the GitHub Models preset's HTTPS base URL and Bearer authentication
   aligned with the documented API.
2. Keep `GITHUB_TOKEN` as a convenient environment-variable default, but allow
   the user to enter and store a key through the existing endpoint key UI.
   Document that the value must be one GitHub currently accepts for GitHub
   Models; do not imply that any token named `GITHUB_TOKEN` is automatically
   valid.
3. Keep model IDs user-editable. Fetch Models may populate IDs where the API
   supports the listing endpoint; a failed or incomplete listing must not
   prevent users from entering a documented model ID manually.
4. Add or update preset model examples only after verifying them against the
   official catalogue. Avoid a hard-coded catalogue that goes stale.

### 3. Verify model compatibility with HiLo's shared request path

For each candidate model, test the actual API behavior rather than assuming
that the phrase "OpenAI-compatible" guarantees all features. Confirm:

- streaming Chat Completions responses and finish reasons;
- function/tool calling with HiLo's tool schemas and multiple tool rounds;
- the accepted token-limit field (`max_tokens` or
  `max_completion_tokens`) and behavior when omitted;
- model-specific errors, refusals and context limits; and
- whether model listing is available to the same credential.

If a model lacks a feature, surface the limitation or select a compatible model.
Do not silently remove HiLo's tools or weaken the app's local mode safeguards
for a particular provider. If the official API has a stable, documented
request difference that cannot be represented by the existing endpoint fields,
propose a narrowly scoped, optional endpoint capability only after establishing
that configuration alone is insufficient.

### 4. Preserve credential and endpoint safety

- Continue to require HTTPS for remote endpoints and send the credential only
  through the configured authentication header.
- Keep secrets out of settings JSON, logs, error text, command-line arguments
  and test fixtures. Use the existing key store/environment-variable flow and
  private temporary curl configuration.
- Do not add a Copilot OAuth login, device flow, session-cookie import, or
  credential scraping as part of this feature. Any future authentication flow
  would need a separate design based on a supported public API and explicit
  user consent.
- Explain that prompts, project context, file contents requested by the model
  and tool results are sent to the configured provider, as with other remote
  endpoints.

### 5. Test in layers

1. **Portable unit tests:** verify the GitHub Models preset values, endpoint
   validation and JSON round-trip; verify request serialization for a selected
   model and token-limit setting; cover representative streaming tool-call
   fragments, completion and error responses.
2. **Transport tests:** verify the configured base URL, Bearer header, model
   listing request and safe handling of HTTP errors, without real credentials.
3. **Manual opt-in integration:** on a development account authorized for
   GitHub Models, check model listing (if supported), one streamed text reply,
   one tool call and a second turn after the tool result. Never make this a
   credential-dependent CI test; do not record tokens or private prompt data.
4. **Haiku verification:** build the application and run its test suite on
   Haiku, then exercise the endpoint editor and a short conversation.

### 6. Document user setup and limitations

The user guide should explain that GitHub Models is configured under
**View > Settings > Chat > OpenAI-compatible endpoints**; how to choose the
preset, provide a valid key, fetch or enter a model ID, and select it for a new
conversation; and that model availability and permissions are controlled by
GitHub and can change. Explicitly distinguish GitHub Models API access from
GitHub Copilot subscription entitlements. Link this plan from the Chat section
of the guide when that section is next edited.

## Completion criteria

- The feature uses only GitHub's documented public model-inference API; no
  private Copilot endpoint or undocumented authentication flow is present.
- A valid, authorized user can configure an available model through the
  existing endpoint editor without source changes.
- Streaming, tool use, errors and credential handling have automated coverage
  where possible and a documented manual verification path for the real API.
- Setup instructions accurately describe token requirements and do not promise
  that Copilot plan access implies GitHub Models API access.

## References to implementation

- `src/core/ChatEndpoint.h` and `src/core/ChatEndpoint.cpp` — endpoint fields,
  validation, presets, URLs and settings serialization.
- `src/ui/ChatEndpointWindow.cpp` — endpoint editor and model-list fetch flow.
- `src/core/ChatCompletions.cpp` — request conversion and streamed response
  assembly.
- `src/core/ChatTransport.cpp` — request headers and curl configuration.
- `docs/user-guide.md`, section **Chat > OpenAI-compatible endpoints** — user
  setup and existing endpoint behavior.

For changing API details, consult GitHub's current official GitHub Models
 documentation and model catalogue before updating defaults or token guidance.
