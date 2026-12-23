# Web interface and REST API

NyrexVJ can be controlled from a web page in a browser, on the same computer or, if you allow it, from a phone or a tablet in the same network. The page talks to a small HTTP server inside the program, and the same server is a documented REST API for scripts. **It is off by default.** Nothing listens until you turn it on.

This page describes version 1 of the API, which came with v0.36.0, and the optional WebSocket stream that came with v0.97.0. The decisions behind them are in [ADR 0029](adr/0029-rest-api.md) and [ADR 0091](adr/0091-websocket-stream-on-the-existing-web-interface.md).

## Turning it on

1. Open Settings, Control, Web interface.
2. Tick *Turn on the web interface*. The page shows `Listening on port 9020` (the default) and, below it, the token.
3. Click *Open web interface*. The address it opens has the form `http://127.0.0.1:9020/#token=...`. The token sits behind the `#`, so the browser never sends it to the server and the page removes it from the address bar at once.

To use it from another device, also tick *Allow other devices on the network* and open `http://<IP address of this computer>:<port>/` there. Then paste the token into the field on the page (*Copy token* on the Settings page copies it, *Show* reveals it). **Anyone on the network who has the token can then control NyrexVJ, and the connection is not encrypted.** Only do this in a network you trust. NyrexVJ does not open a firewall port, does not forward a port and does not announce itself (no mDNS, no UPnP); the operating system may ask you to allow the connection.

The port can be 1024 to 65535. If it is taken, the Settings page shows the error and *Try again*. *New token* replaces the token at once; every browser and script that used the old one is locked out.

## What the page can do

Status line (composition, tempo, frame rate, output size), master level, blackout, tap tempo, the 16 decks (the used ones can be activated, with previous and next), a trigger for every column, every layer of the show with its clip cells (a click starts the clip), opacity, bypass, solo and clear for each layer, the factory looks and your own looks (load), and the outputs (read only). The page grows and shrinks with the show, up to 16 layers and 32 columns. It follows the language of the browser: English, German, Spanish, French, Italian, Portuguese, Dutch, Japanese, Polish, Russian, Turkish, Swedish, Czech, Danish, Korean and Chinese. It works on a phone (large buttons, no sideways scrolling) and polls about twice a second, slower when the tab is in the background.

## The API

Everything is under `/api/v1/`. Every address needs the header `Authorization: Bearer <token>`. Requests with a body need `Content-Type: application/json`. Replies are JSON. An error looks like `{"error":{"code":"cell_empty","message":"This cell has no clip"}}`.

| Method and address | What it does |
| --- | --- |
| `GET /api/v1` | Name, API version and the list of endpoints |
| `GET /api/v1/status` | Program and API version, composition name, tempo, beats per bar, active deck, blackout, master level, frame rate, output size, audio active |
| `GET /api/v1/controls[?prefix=layer/1]` | All control ids with kind and value (0 to 1) |
| `GET /api/v1/controls/{id}` | One control, for example `master/level` or `layer/2/fx/1/param/3` |
| `PUT` or `POST /api/v1/controls/{id}` | Set a control: `{"value": 0.5}` or `{"value": true}`. A trigger needs no body. The value must be 0 to 1 |
| `GET /api/v1/layers`, `GET /api/v1/layers/{n}` | The layers of the show (4 at first, up to 16): opacity, bypass, solo, speed, scale, running column, the clips of the shown columns (8 at first, up to 32) and the effect slots. A layer or column beyond the size of the show answers 404 |
| `POST /api/v1/layers/{n}/clips/{column}/trigger` | Start the clip in that cell (409 `cell_empty` if there is none) |
| `POST /api/v1/layers/{n}/clear` | Stop the layer |
| `PUT /api/v1/layers/{n}/clips/{column}` | Put a clip from the library into the cell: `{"clip": 3}` (the number in `/clips`, from 1) or `{"name": "Plasma"}`. 404 if the clip does not exist, 409 `locked` on a locked layer |
| `DELETE /api/v1/layers/{n}/clips/{column}` | Empty the cell; a clip that plays there stops |
| `PUT /api/v1/layers/{n}/effects/{1..32}` | Put an effect into the slot with its default values: `{"effect": "Kaleido"}` (a name from `/effects`) |
| `DELETE /api/v1/layers/{n}/effects/{1..32}` | Empty the slot |
| `PUT` or `DELETE /api/v1/master/effects/{1..32}` | The same for the effect chain of the master (since 0.127.0) |
| `PUT` or `DELETE /api/v1/groups/{1..8}/effects/{1..32}` | The same for a layer group (since 0.127.0) |
| `PUT` or `DELETE /api/v1/layers/{n}/clips/{column}/effects/{1..32}` | The same for the own effect chain of the clip in that cell; 404 for an empty cell (since 0.127.0) |
| `POST /api/v1/layers`, `POST /api/v1/columns` | Add an empty layer or column, at the end or at `{"at": 2}`. The reply gives the new number as `{"index": 3}`; 409 `not_possible` when the show is full (since 0.127.0) |
| `DELETE /api/v1/layers/{n}`, `DELETE /api/v1/columns/{column}` | Remove a layer or column with everything in it; the last one always stays (since 0.127.0) |
| `PUT /api/v1/layers/{n}/text` | Set the text of the text clip that plays on the layer, or of the Text effect of the clip or the layer: `{"text": "..."}` with at most 2000 bytes, `\n` starts a new line. An empty text brings the text of the file back. It is not saved with the text file. 409 `no_text` if the layer has neither. The same as `/nyrex/layer/N/text` over OSC |
| `PUT /api/v1/layers/{n}/blend` | Set the blend mode: `{"blend": "Screen"}` (any name of the blend mode list, case does not matter) |
| `POST /api/v1/columns/{column}/trigger` | Trigger a column |
| `GET /api/v1/decks` | The 16 decks with name, `used` and `active` |
| `POST /api/v1/decks/{1..16}/activate`, `POST /api/v1/decks/next`, `.../previous` | Switch the deck (409 `deck_not_used` for an empty deck) |
| `GET /api/v1/clips`, `GET /api/v1/effects` | The clip and effect library |
| `GET /api/v1/clips/{n}/thumbnail` | The thumbnail of library clip n as a PNG picture (since 0.126.0) |
| `POST /api/v1/clips/import` | Import files into the library: `{"paths": ["/path/a.mp4", ...]}`. 400 for an empty list or a path that is not text (since 0.126.0) |
| `GET` or `PUT /api/v1/title` | The title of the running track. Set it with `{"title": "...", "artist": "..."}`, `artist` is optional and put in front with a dash, each text has at most 200 bytes. An empty title clears it. It is shown by `{title}` in a text clip and starts songs of the DJ show with a title trigger, like the title file and `/nyrexvj/dj/title` over OSC (since 0.137.0) |
| `GET /api/v1/presets` | `factory` and `user` preset names |
| `POST /api/v1/presets/load` | `{"source":"factory"\|"user","name":"..."}` |
| `GET /api/v1/outputs` | The four outputs: name, enabled, open, fullscreen, monitor, NDI |
| `GET`, `PUT` or `DELETE /api/v1/controls/{id}/animation` | The animation of a control as JSON (404 when it has none), set it with the same fields, or remove it. At most 128 animations (409 `full`) (since 0.129.0) |
| `GET /api/v1/monitors/output.png`, `.../output.jpg`, `.../preview.png`, `.../preview.jpg` | The picture of the output or the Preview window (since 0.129.0) |
| `GET` or `PUT /api/v1/audio-effects` | The settings of the clip sound effects as JSON, or set them (since 0.129.0) |
| `POST /api/v1/files/check` | `{"paths": [...]}` with up to 256 paths; for each: `exists`, `kind` and `canOpen` (since 0.129.0) |
| `GET /api/v1/media` | The media clips of the library with name, `missing`, and for videos codec, size, frame rate, length and alpha (since 0.129.0) |
| `POST /api/v1/layers/{n}/move`, `POST /api/v1/columns/{column}/move` | Move a layer or column: `{"to": 3}` (since 0.129.0) |
| `POST /api/v1/layers/{n}/swap`, `POST /api/v1/columns/{column}/swap` | Swap two layers or columns: `{"with": 2}` (since 0.129.0) |
| `POST /api/v1/layers/{n}/clips/{column}/swap` | Swap two cells: `{"layer": 2, "column": 5}` (since 0.129.0) |
| `GET /api/v1/media/file?name=<clip>&offset=<byte>` | Up to 4 MiB of the file of a media clip from that byte on, as `application/octet-stream`. `X-NyrexVJ-Size` gives the size of the whole file and `X-NyrexVJ-File` its file name. 404 for a clip that is not a media file on this computer, 416 for an offset past the end. A follower uses it for Get the missing media; the file is read on the main thread, so fetch media before the show and not during it (since 0.131.0) |

The control ids are the ones of OSC and MIDI mapping (Settings, Control lists them), and a write takes the same way as an OSC message or a cue: it goes through the control system on the main thread. There is no second control logic. `HEAD`, `OPTIONS`, `DELETE` and other methods answer 405.

```
TOKEN=$(cat ~/.config/NyrexVJ/api_token)
curl -H "Authorization: Bearer $TOKEN" http://127.0.0.1:9020/api/v1/status
curl -X PUT -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" \
     -d '{"value":0.4}' http://127.0.0.1:9020/api/v1/controls/master/level
curl -X POST -H "Authorization: Bearer $TOKEN" http://127.0.0.1:9020/api/v1/layers/1/clips/3/trigger
```

Status codes: 200 done, 400 a request that cannot be read or a value out of range, 401 token missing or wrong, 403 the Host or Origin is not allowed, 404 unknown address, control or preset, 405 method not allowed, 408 the client was too slow, 409 the cell or deck is empty, 413 body over 64 KiB, 414 address too long, 415 not JSON, 417 and 501 for features the server does not support (`Expect`, chunked bodies), 422 the preset file is damaged, 429 too many requests or locked out (`Retry-After` says how long), 431 header too large or too many headers, 503 the program did not answer within a second (`busy`) or has no state yet, 505 not HTTP/1.x.

### What the API does not do

By design (see the ADR) these are not in version 1 and wait for a maintainer decision: saving or deleting presets, recording, listing videos with their codec, uploading files, several users with different rights, encryption (TLS), and any form of discovery. The WebSocket stream below covers the live state and the control ids; it adds none of these. Show sync over several computers (Prompt 20) and shared editing (Prompt 33) are separate topics and not part of this interface.

## Your own page

Since 0.126.0 the web interface serves files from the folder `web` in the data folder under `/custom/`, but only when that folder has an `index.html`. Names may hold letters, digits, `-`, `_` and `.`, and the types are html, js, css, json, png, jpg, svg, webp, gif, txt, woff2 and ico, each at most 8 MB. Like the built-in page, the files are served without a token; the API calls from the page need the token.

## MCP

`POST /api/v1/mcp` speaks the Model Context Protocol as JSON-RPC 2.0, with the same token as the rest of the API. It answers `initialize`, `ping`, `tools/list` and `tools/call` with plain JSON replies and sends no server-sent events. The tools map onto the routes above, so they follow the same checks: `get_status`, `list_clips`, `list_effects`, `list_controls`, `get_control`, `set_control`, `trigger_clip`, `clear_layer`, `trigger_column`, `activate_deck`, `list_presets`, `load_preset`, and since 0.125.0 `set_cell`, `clear_cell`, `set_effect`, `clear_effect` and `set_blend_mode`, which build a composition through the routes above, and since 0.126.0 `import_files`, which imports files into the library like `POST /api/v1/clips/import`. Since 0.127.0 `add_layer`, `remove_layer`, `add_column`, `remove_column` and `set_owner_effect` change the structure of the show and the effects of the master, a group or a clip, and the effect slots go from 1 to 32. A tool that fails returns a result with `isError` and the message of the route. The code is in `src/control/mcp.cpp`, the tests in `tests/test_mcp.cpp`. It was not tried with a real AI assistant.

Since 0.127.0 the web interface section in Settings, Control has three buttons. Save package for Claude Desktop writes `NyrexVJ.mcpb` into the data folder: a zip with `manifest.json` and a small Node.js script that passes the messages of Claude Desktop on to `/api/v1/mcp` with the token. Copy command for Codex copies `codex mcp add nyrexvj -- npx -y mcp-remote <address> --header "Authorization: Bearer <token>"`, and Copy settings for other apps copies an `mcpServers` block for apps that read their MCP servers from a JSON file. The package and both texts contain the token. The package is built by `src/control/mcp_bundle.cpp`; it was not opened in Claude Desktop here.

## WebSocket stream

Polling twice a second is fine for a page and poor for an app that wants to follow the show: a fader moved on the stage shows up late, and every poll asks for everything. The optional WebSocket stream keeps one connection open, sends only what changed, and takes control changes on the same connection. **It is off by default and read-only by default.** It runs on the same server, with the same token, the same control ids and the same path to the main thread as the REST API; there is no second control logic. The page of the web interface keeps polling.

### Turning it on

Turn on the web interface first. Then tick *Turn on the WebSocket stream* in Settings, Control, Web interface. The address is `ws://127.0.0.1:<port>/api/v1/ws`, for example `ws://127.0.0.1:9020/api/v1/ws`. A client that connects can read the state and nothing else until you also tick *Allow changes through the WebSocket*. Both choices are saved (`apiWebSocket`, `apiWebSocketWrite`), both are off in a new installation, and ticking either one restarts the server for a moment. With *Allow other devices on the network* off, only this computer can connect. The Settings page shows the address, the number of connected clients, the messages sent and received and how many clients were closed for being too slow. With the stream off, the address answers 404 like any unknown address.

### Connecting

A normal WebSocket handshake: `GET /api/v1/ws` with `Upgrade: websocket`, `Connection: Upgrade`, `Sec-WebSocket-Version: 13` and a `Sec-WebSocket-Key`. Other versions get 426 with `Sec-WebSocket-Version: 13`. A client may offer the subprotocol `nyrexvj.v1`; it is confirmed if offered. If a client offers only other protocol names the handshake fails with 400 `unsupported_protocol`. No extensions are negotiated (no compression). The `Host` and `Origin` rules are the ones of the REST API, so a page from another site cannot open the stream.

There are two ways to sign in, and the token is never read from the address:

1. **Header.** Send `Authorization: Bearer <token>` with the handshake. A wrong token gets 401 and counts toward the lockout (five wrong tokens in a minute lock the address out for a minute, the same counter as REST).
2. **First message.** A browser page cannot set a header on a WebSocket, so the stream may open without one. The first message must then be `{"type":"auth","token":"<token>"}` within 5 seconds. Anything else, a wrong token or silence closes the stream with 1008. A wrong token counts toward the lockout.

After signing in the server sends `hello`. The handshake counts as one request for the rate limit of the address.

### Messages

Every message is one JSON object in a text frame, at most 8192 bytes, nested at most 12 levels, with a string `type`. A message may carry an `id` (a string of up to 64 bytes or a whole number); the answer to it carries the same `id`. A binary frame closes the stream with 1003.

| Client sends | What it does |
| --- | --- |
| `{"type":"auth","token":"..."}` | Sign in (only needed if the handshake had no header) |
| `{"type":"subscribe","topics":["status","controls:layer/1/"],"rate":10}` | Follow topics. Answered by `ack` and then one `state` per topic. `rate` is optional, 1 to 30 updates a second, default 10, and counts for the whole connection |
| `{"type":"unsubscribe","topics":["status"]}` | Stop following topics. Unknown names are ignored |
| `{"type":"control","control":"layer/1/opacity","value":0.5}` | Set a control. Needs the right to change. A trigger needs no `value` |
| `{"type":"title","title":"...","artist":"..."}` | Set the title of the running track, as `PUT /api/v1/title`. Needs the right to change. Answered by `result` with `control` `title` (since 0.137.0) |
| `{"type":"resync"}` | Send `state` again for every topic that is followed |
| `{"type":"ping"}` | Answered by `pong` |

| Server sends | What it means |
| --- | --- |
| `{"type":"hello","version":1,"apiVersion":1,"app":"0.97.0","rights":["read","write"],"topics":[...],"rate":10,"limits":{...},"revision":123}` | Signed in. `version` is the version of this schema, `rights` says whether changes are allowed, `limits` lists the limits of this connection |
| `{"type":"ack","id":...}` | The message was accepted. `subscribe` adds `topics` and `rate` |
| `{"type":"state","topic":"status","seq":1,"revision":124,"data":{...}}` | The whole content of a topic |
| `{"type":"delta","topic":"status","seq":2,"revision":125,"changes":{...}}` | Only what changed since the last message of that topic |
| `{"type":"result","id":...,"ok":true,"control":"layer/1/opacity","value":0.5}` | A control change was done. `value` is the value the control has now |
| `{"type":"error","id":...,"code":"...","message":"..."}` | A message was refused. The stream stays open unless the text says otherwise |
| `{"type":"pong","id":...}` | Answer to `ping` |

### Topics

| Topic | Content of `data` and `changes` |
| --- | --- |
| `status` | `version`, `composition`, `bpm`, `beatsPerBar`, `activeDeck` (1 to 16), `blackout`, `masterLevel`, `fps` (whole number), `width`, `height`, `audioActive` |
| `layers` | Keys `"1"` up to the number of layers of the show (4 at first, up to 8); each is the layer object of `GET /api/v1/layers/{n}` without `index`: opacity, bypass, solo, speed, scale, `activeColumn`, the 8 clips and the 4 effect slots. A delta carries the whole object of each layer that changed |
| `decks` | Keys `"01"` to `"16"` with `name`, `used`, `active`. A delta carries the whole object of each deck that changed |
| `outputs` | Keys `"1"` to `"4"` with the output object of `GET /api/v1/outputs` without `index` |
| `controls` | Every control id with its value from 0 to 1. A delta carries the ids that changed |
| `controls:<prefix>` | The same for the ids that start with the prefix, for example `controls:layer/1/` or `controls:master/`. A prefix that matches nothing is refused with `unknown_topic` |

At most 16 topics can be followed at once, and at most 16 in one message. Following a topic that is already followed sends its `state` again and keeps its `seq`.

### How updates work

The server does not keep a queue of old changes. For every followed topic it remembers what that client was last sent, compares it with the current state at most `rate` times a second and sends the difference. A client that reads slowly therefore receives fewer and larger messages, never old ones. When a `controls` topic changes in at least 16 ids and in more than half of them, a `state` is sent instead of a `delta`. Control values are rounded to four decimals and a change smaller than that is not sent. `seq` counts up by one for each message of a topic on a connection. The main thread publishes the state every 0.05 seconds while a stream is open (every 0.25 seconds otherwise), so about 20 updates a second is the most any client can see. `revision` increases with every published state and starts again at 1 when the program starts.

A client that finds a gap in `seq`, a delta for a key it does not know or any message it cannot apply sends `resync`. After a lost connection a client signs in and subscribes again and replaces its copy with the new `state`; it does not resend commands, because it cannot know whether the last one was done. Wait 1, 2, 4 and so on up to 30 seconds with some random spread before trying again.

### Changing controls

`{"type":"control","id":"a1","control":"layer/2/opacity","value":0.4}` goes through the same queue as REST: at most 64 commands wait for the whole server, the main thread runs at most 16 a frame, and the command is run on the main thread like an OSC message. `result` means it was run; the new value of the whole program arrives with the next delta. A connection may have 16 commands waiting. A command that was not run within one second is cancelled and answered with `timeout`, and it is never run later. Values are numbers from 0 to 1 or `true` and `false`.

### Errors and closing

| `code` | Meaning |
| --- | --- |
| `bad_json`, `bad_message`, `unknown_type` | The message cannot be read, has a wrong field or an unknown `type` |
| `unauthorized` | A wrong token; the stream is closed with 1008 |
| `unknown_topic`, `bad_rate`, `too_many_subscriptions` | A topic, rate or number of topics that is not allowed |
| `starting` | The program has not published a state yet; try again |
| `forbidden` | Changes are not allowed on this connection |
| `unknown_control`, `missing_value`, `invalid_value`, `value_out_of_range` | The control or the value is not valid |
| `too_many_pending`, `busy`, `timeout` | Too many commands from this connection, a full queue, or no answer within a second |
| `rate_limited` | More than 50 messages a second (a burst of 100); the message was dropped |
| `rejected`, `not_found` | The control system did not accept the value |

The server closes with: 1000 when the client asked, 1001 when the server stops, the stream is turned off or a ping went unanswered, 1002 for a broken frame, 1003 for a binary frame, 1007 for text that is not UTF-8, 1008 for a failed or missing sign in, ten invalid messages in a row, or a client that kept going after 100 dropped messages in 10 seconds, 1009 for a message over 8192 bytes, 1013 for a client that does not read fast enough. The server sends a ping after 20 seconds without a message and closes with 1001 if there is no answer within 10 seconds; browsers answer on their own. Frames from the client must be masked, as the standard requires.

### Limits

| What | Limit |
| --- | --- |
| Open streams | 16 for the program, and the 8 connections an address may have |
| Message size | 8192 bytes, nesting 12 |
| Messages from a client | 50 a second, burst 100 |
| Invalid messages in a row | 10 |
| Topics followed | 16 |
| Updates a second | 1 to 30, default 10 |
| Commands waiting | 16 per connection, 64 for the server |
| Output waiting for a slow client | updates pause above 256 KiB; the client is closed with 1013 after 10 seconds there or at once above 1 MiB |
| Time to sign in | 5 seconds |
| Closing handshake | 2 seconds |

### Security

Everything under *Security model* applies. In addition: the stream is read-only until you allow changes; a failed sign in counts toward the same lockout as REST; the token is never taken from the address, so it cannot end up in a log or in the browser history; client frames must be masked, unknown opcodes, reserved bits, extensions and fragmented control frames are protocol errors; text is checked as strict UTF-8; and no part of the stream waits for a client, because every socket is non-blocking and the main thread never touches a socket.

**There is no TLS.** `ws://` is not encrypted, like the rest of the interface, so on a shared network someone can read the token and the traffic. TLS needs a library and a way to keep a certificate, which is a decision for the maintainer (see [ADR 0091](adr/0091-websocket-stream-on-the-existing-web-interface.md) and [ADR 0125](adr/0125-collaboration-and-websocket-security-central-redaction-address-cap-and-independent-clients.md)). For `wss://` put a reverse proxy with TLS in front of the program, as described in the next section. A page of another address can use the stream only when you list its origin under [Allowed web origins](#allowed-web-origins).

### Remote access behind a TLS proxy

This section is a description of how the program reacts to a proxy and of two example configurations. **Neither example was run against nginx or Caddy, and no browser and no second computer was involved** (see the end of this page). What did run is a stand-in proxy written in Python (`scripts/test_collab_tls.py`, part `web`), which follows the rules of the examples (answer 403 to an `Origin` that is not the page's own, then send `Host: 127.0.0.1:<port>` and `Origin: http://127.0.0.1:<port>`) with a certificate that the script made itself, in front of the real program: HTTPS and `wss://` worked through it, a page of another site was refused by it, and a capture of the wire between client and proxy held the token neither going up nor coming down (the same capture without TLS held it). That checks how the program behaves behind a proxy that does what the examples say; it does not check the syntax of the examples. It is not legal advice and not a promise of security. A proxy that is set up wrongly can leave the program less safe than without one, and who may reach your show, and what the law says about that where you are, is your decision.

What the program does and does not do behind a proxy, read from the code of `src/control/api_security.cpp`, `api_router.cpp` and `api_ws.cpp`:

- **Keep `Allow other devices on the network` off.** The program then listens on `127.0.0.1` only and the proxy has to run on the same computer. The `Host` header must then be `localhost`, `127.x.x.x` or `[::1]` with the port of the program, so the proxy has to send `Host: 127.0.0.1:<port>`. Caddy passes the original `Host` on unless told otherwise; nginx sends the name of the upstream. Set it in both.
- **`Origin` is compared with the program's own address.** A browser page served by the proxy sends `Origin: https://show.example.org`, which the program refuses (403). A proxy may rewrite `Origin` to `http://127.0.0.1:<port>`, but then the proxy is the one that has to refuse a page of another site, because the program can no longer see it. Both examples below compare `Origin` with the one address that the page is served from, answer 403 for anything else, and only then rewrite it. A request without `Origin` (a script, an app) is let through, as in the program. A way without a rewrite: list the origin of the page under [Allowed web origins](#allowed-web-origins); the proxy then passes `Origin` on unchanged and the program does the check (`Host` must still be rewritten, because the `Host` check does not depend on the list). `Sec-Fetch-Site` is forwarded unchanged, so a page of another site is refused by the program as well (it must be `same-origin` or `none`).
- **The token is not a cookie.** It travels in `Authorization: Bearer` or in the first `auth` message, never in the address. A page of another site has no way to attach it, which is why the stream has no cookie to steal; the token still has to stay out of the proxy's logs (do not log the `Authorization` header and do not put the token in a link).
- **Every client looks like `127.0.0.1`.** The program does not read `X-Forwarded-For`. The limit of 8 connections per address, the lockout after five wrong tokens in a minute and the request limit are therefore shared by everybody behind the proxy: one person who guesses wrong tokens locks everybody out for 60 seconds. Limit the rate of requests and of connections per client in the proxy as well.
- **Silence.** The program sends a ping after 20 seconds without a message and closes the stream if no pong comes within 10 more seconds, so an idle timeout of 60 seconds or more in the proxy does not cut a stream that is alive.

nginx, in the `http` block (a certificate, a host name and the port 9020 are examples):

```
map $http_upgrade $connection_upgrade {
    default upgrade;
    "" close;
}

map $http_origin $nvj_origin_ok {
    default 0;
    "" 1;
    "https://show.example.org" 1;
}

server {
    listen 443 ssl;
    server_name show.example.org;
    ssl_certificate /etc/ssl/show.example.org/fullchain.pem;
    ssl_certificate_key /etc/ssl/show.example.org/privkey.pem;
    ssl_protocols TLSv1.2 TLSv1.3;

    location / {
        if ($nvj_origin_ok = 0) {
            return 403;
        }
        proxy_pass http://127.0.0.1:9020;
        proxy_http_version 1.1;
        proxy_set_header Host 127.0.0.1:9020;
        proxy_set_header Origin http://127.0.0.1:9020;
        proxy_set_header Upgrade $http_upgrade;
        proxy_set_header Connection $connection_upgrade;
        proxy_read_timeout 120s;
    }
}
```

Caddy:

```
show.example.org {
    @foreign {
        header Origin *
        not header Origin https://show.example.org
    }
    respond @foreign 403
    reverse_proxy 127.0.0.1:9020 {
        header_up Host 127.0.0.1:9020
        header_up Origin http://127.0.0.1:9020
    }
}
```

The syntax of both examples was written from the documentation of the two programs as remembered and was never given to nginx or Caddy; check it with `nginx -t` and `caddy validate` before you rely on it.

The browser then connects to `wss://show.example.org/api/v1/ws`. Anything that the proxy lets through reaches the token check of the program, which is still the only login; a proxy with a password in front of it (basic authentication, a VPN or an access service) is an additional layer that this page does not describe. A header set like the one the proxy sends (`Host: 127.0.0.1:<port>`, `Origin: http://127.0.0.1:<port>`, the `Sec-Fetch-Site: same-origin` of a browser page) was sent to the program by `scripts/test_collab_ws.py` (scenario `origin`) and accepted, and the stand-in proxy of `scripts/test_collab_tls.py` sent it through TLS (30 checks); the files and commands of nginx and Caddy were not checked. To run the same checks against a proxy that you started yourself, use `--proxy-port`, `--backend-port`, `--cafile` and `--public-origin` of that script; that mode was run only against a second copy of the stand-in that was started separately (the checks of what the proxy forwards are left out), never against nginx or Caddy.

## Allowed web origins

By default only the page that NyrexVJ serves itself can use the interface and the stream from a browser: an `Origin` header must be the address the program is reached at, a page of another address gets 403, and no answer carries a CORS header. If a web page of your own (a control page that you host on another address, an app in a browser) should use it, list its origin in **Settings, Control, Web interface, Allowed web origins** (`apiAllowedOrigins` in `settings.json`). The list is empty in a new installation and in every settings file that has no such key, so nothing changes for an old file; the key is written only when the list is not empty.

- **What an entry is.** A scheme, a host and an optional port, without a path: `https://control.example.com` or `http://192.168.1.20:8080`. Entries are separated by commas or spaces, are compared in lower case, and a default port (`:443` on https, `:80` on http) is dropped. At most 16 are used. `*`, `null`, an address with a path, a query or a user name, and anything else that is not an origin is not used; the page names it in red under the field and the log gets the count. The field holds 512 characters, the file 1,024. Changing the list restarts the server for a moment, like the other choices of that page.
- **What it allows.** A request or a stream handshake with that `Origin` is no longer refused for its origin, also when the browser sends `Sec-Fetch-Site: cross-site`. REST answers to it carry `Access-Control-Allow-Origin` with the origin of the page (never `*`) and `Vary: Origin`, and never `Access-Control-Allow-Credentials`. The preflight request (`OPTIONS` with `Access-Control-Request-Method`) is answered with 204, `Access-Control-Allow-Methods: GET, POST, PUT`, `Access-Control-Allow-Headers: Authorization, Content-Type` and a maximum age of 600 seconds. An answer to an origin that is not listed has no CORS header at all.
- **What it does not change.** The token is still needed for everything: a listed origin without a token or with a wrong one gets 401 (or, in the stream, an error and close 1008), and a wrong token counts toward the lockout. The `Host` check stays, so DNS rebinding is still refused for a listed origin. The origin `null` of a sandboxed page or a file is never accepted. **A site that you list can do everything that the token can do**, so list only sites that you control and serve them over TLS.
- **How it was checked.** `nvj_ws_origin_tests` runs the function, the router and the stream handshake without a socket, and the scenario `origin-list` of `scripts/test_collab_ws.py` sends the same cases to the real program with a list in its `settings.json` (a listed origin, its capital letters, another port, another scheme, a subdomain, a longer name, `null`, an empty `Origin`, `*` in the list, a missing and a wrong token, a foreign `Host`, REST with and without a token, the preflight, and a list that is not text). A real browser was not used, so what a browser makes of these headers was not tested (`M-WS-6` in [TESTING.md](TESTING.md)).

## Security model

The threat is a web page in your browser, or another device on the network, that wants to press buttons in your show.

- **Off by default, local by default.** The server listens on `127.0.0.1` only. `Allow other devices on the network` makes it listen on all addresses and shows a warning. On Windows the port is opened exclusively, so another program cannot share it.
- **Token.** 256 bits from the operating system (`BCryptGenRandom`, `/dev/urandom`; if that fails the interface stays off with a message), sent as a bearer token, compared in constant time. It lives in the file `api_token` in the data folder, not in `settings.json` (people attach that file to bug reports), is written with mode 0600 on Linux through a temporary file and an atomic rename, and is never logged. On Windows the file inherits the rights of your profile folder; nothing more is set or checked. On Linux, when the program reads the file and finds that other users can read it (for example after a copy), it sets 0600 and writes one line to the log. A token has no expiry date: **New token** replaces it, restarts the listener and signs out every open page (read from the code and tested for the router, not by pressing the button), and a router that is built with a new token refuses the old one. The page itself (HTML, script, style, language file) is served without the token and contains no secret.
- **Browsers.** The `Host` header must be `localhost`, `127.x.x.x` or `[::1]` with the right port (an IPv4 address of another device only when other devices are allowed), which defeats DNS rebinding. `Origin`, if present, must be exactly this server, and `Sec-Fetch-Site` must be `same-origin` or `none`. There are no CORS headers unless you list an origin under [Allowed web origins](#allowed-web-origins), so a page from another site cannot read an answer and a preflight request fails. Sending JSON needs `Content-Type: application/json`, which a plain HTML form cannot do. The page is served with a strict Content-Security-Policy (`default-src 'none'`; script, style, connect and images only from itself, no inline script, no framing), `no-store`, `nosniff`, `X-Frame-Options: DENY` and `no-referrer`.
- **Limits.** 40 requests a second per address (a burst of 80), five wrong tokens in a minute lock the address out for a minute, at most 32 connections and 8 per address, 256 remembered addresses, a header over 8 KiB or 48 headers, a body over 64 KiB, an address over 2048 bytes, JSON nested deeper than 12 levels, a client that sends the header slower than 5 seconds or the request slower than 10 seconds are all refused. The parser is strict: no chunked bodies, no `Transfer-Encoding`, no duplicate `Host` or `Content-Length`, no bare line feeds or NUL bytes, no `.`, `..`, encoded slashes or NUL in the path. Every connection is closed after one answer.
- **Not covered.** There is no encryption; on a shared network someone can read the token. Whoever has the token can do everything the API does, including loading a look in the middle of a show. A program running as you can read the token file. See the list of what was not tested at the end.

## How it stays out of the way of the show

The server runs on one extra thread at background priority and does no work per client thread: a poll based state machine handles all connections. **It never touches the engine, the composition or the control system.** It reads an immutable snapshot that the main thread builds every quarter second and after every command (about 9 µs, measured; every 0.05 seconds while a WebSocket stream is open), and it hands writes to a queue of at most 64 commands. The main thread drains at most 16 commands per frame before it updates the engine and runs them through the same code as OSC. The server waits for the answer for one second at most; after that the request is cancelled (a command that timed out is never run later) and the client gets 503 `busy`. A stuck main thread therefore cannot block the server, and the server cannot block the main thread. File access for presets is on the server thread (the text of a user preset is read there), and parsing happens on the main thread because it reads the global libraries. No network or file operation runs on the render thread. With the interface off, the cost per frame is one boolean check.

## Measurements

On the build server (Linux, 2 cores, 8 GB, Mesa llvmpipe software OpenGL, no graphics card), 960 x 540, 240 frames per phase paced at 60 frames a second, `NyrexVJ --bench-api 240`, one run. The frame time is render plus `glFinish` on a software renderer that uses both cores, so the absolute numbers say nothing about a graphics card. What counts is the difference between the phases.

| Phase | Frame average | p50 | p95 | p99 | API update per frame (average) | longest API update | CPU, in percent of one core |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Off (baseline) | 41.8 ms | 40.9 | 52.1 | 57.9 | 1.9 µs | 0.042 ms | 193 % |
| On, idle | 39.7 ms | 38.6 | 48.9 | 53.9 | 7.4 µs | 0.090 ms | 193 % |
| On, 3 clients polling and writing (54 requests a second) | 38.4 ms | 37.5 | 45.3 | 48.4 | 33.9 µs | 0.102 ms | 194 % |
| On, flood: 6 client threads, 49,267 requests a second | 70.7 ms | 71.3 | 91.0 | 108.9 | 35.7 µs | 0.106 ms | 195 % |
| Stream on, no client | 37.5 ms | 36.6 | 45.0 | 48.4 | 7.7 µs | 0.093 ms | 195 % |
| Stream on, 8 clients (4 of them write) | 39.7 ms | 39.1 | 46.5 | 50.8 | 71.1 µs | 0.291 ms | 193 % |
| Stream on, 8 clients and 3 polling clients | 38.5 ms | 38.2 | 45.6 | 55.9 | 68.5 µs | 0.273 ms | 194 % |
| Stream on, 8 clients, the writers without a pause | 38.8 ms | 38.3 | 45.8 | 52.3 | 74.7 µs | 0.699 ms | 194 % |
| Off again | 37.6 ms | 37.2 | 44.2 | 46.6 | 1.4 µs | 0.018 ms | 193 % |

The two baseline phases differ by 4 ms (the first phase includes warming up), and every phase of the interface in normal use, with or without the stream, lies inside or below that spread. The longest update of the interface on the main thread was 0.7 ms (stream, writers without a pause). The CPU of the process is the same in every phase because the software renderer uses both cores in every phase; this measurement cannot show what the server costs in CPU.

What the three stream phases did, with the numbers of the table above:

| Phase | Control round trip p50 / p95 / p99 / longest | Messages the clients received a second | Rate limited | Closed as too slow | Connections that failed |
| --- | --- | --- | --- | --- | --- |
| 8 clients (4 write) | 13.7 / 21.6 / 26.8 / 33.9 ms | 105 | 0 | 0 | 0 |
| 8 clients and 3 polling clients | 12.7 / 20.4 / 29.5 / 35.1 ms | 107 | 0 | 0 | 2 of 8 |
| 8 clients, the writers without a pause | 38.3 / 45.9 / 52.0 / 54.7 ms | 107 | 0 | 0 | 0 |

A round trip is the time from sending a control message to the `result` message, and it contains one wait for the main thread, which runs queued commands once per frame. It is therefore shorter than one frame when the writers pause and about one frame when they do not. Each writer completed about one command per frame (960 round trips in total in each phase). Two of the eight connections failed in the phase with polling clients; the likely reason is that the polling clients count against the 8 connections per address as well (the benchmark does not record the reason), and the six that connected ran normally. Nobody was closed for being too slow in the benchmark because every benchmark client reads; closing slow clients is covered by the tests below.

**The flood of the REST interface doubled the frame time. That number mixes two things:** the load generator is six busy threads inside the same process on the same two cores that the software renderer also uses, and at that rate nearly every request must have been refused by the rate limiter (the limit is 40 a second), but the benchmark does not count the status codes. The measurement shows that a flood from the same computer is not free on a two core machine; it does not show what a flood costs on a computer with a graphics card and more cores, and it was not repeated with a load generator in a separate process. The writers of the stream cannot flood the way the REST threads did: a client sends the next command only after the answer, so the benchmark never reached the limit of 50 messages a second, and the message flood against the limit is part of `nvj_ws_tests` (see below). Memory and video memory were not measured (the server allocates no GPU resources; the snapshot, the connection table, the pool of at most 64 commands and at most 16 streams with at most 1 MiB of waiting output each are small and bounded).

## Tests

- `nvj_api_tests` (22,055 checks, part of `ctest`): the HTTP parser, including random input and the smuggling and slow client cases; the security functions; the rate limiter; the router on every endpoint; the hub with threads; and the real server on a loopback socket, including a stalled main thread, a slow client, many connections, restart and stop; the page (no inline script, no forbidden calls, all text keys exist in all 8 languages), the token file and the settings, including the two settings of the stream.
- `nvj_ws_tests` (9,104 checks, part of `ctest`): the WebSocket stream. SHA-1, Base64 and the accept key against known values and the example of the standard; strict UTF-8 including overlong forms, surrogates and cut sequences; the frame parser with valid frames, every protocol error, input split at every byte and random input; the session without a socket (sign in, topics and limits, state and deltas, layers and decks, resync, controls through the queue, ping and pong, keep-alive, rate limit, ten invalid messages in a row, bad frames, closing, backpressure and partial writes); the upgrade in the router (every refusal and the lockout); and the real server on loopback sockets: connecting and the first state, sign in by header and by first message, the timeout for signing in, refusals before the upgrade, read-only rights and timeouts, reconnecting, abrupt disconnects, bad frames on the wire, the limit of sockets, restart, stopping the server right after an upgrade (20 rounds: every client is told with 1001), a client that does not read (it is paused and closed with 1013 while a client that reads is not disturbed), 12 clients at 30 updates a second that all end on the same final state without a gap in the sequence numbers, and a burst of handshakes against the rate limit.
- `NyrexVJ --api-selftest` (86 checks, in the Linux CI): the interface through the real engine, now including the stream: it is off by default and answers 404 while off, starts read-only, opens with a token in the handshake or in the first message, refuses a wrong token and a page of another site, refuses a change while read-only and leaves the program alone, and after changes are allowed a control change reaches the engine and comes back as a delta; a value outside 0 to 1, an unknown control and a broken message are refused without closing the stream; a resync sends the whole state again; a binary message closes the stream with 1003; and turning the stream off tells open streams with 1001.
- `NyrexVJ --bench-api [FRAMES]`: the measurement above (`--bench-out` writes JSON).
- `scripts/test_web_ui.mjs`: the page in a real Chrome (46 checks: connecting, no violation of the content security policy, the token leaving the address bar, clicks reaching the program, all sixteen languages, a phone width, the token form, a cross-origin request being blocked). It needs Node, Chrome and `npm install puppeteer-core` in the folder you start it from, and a running NyrexVJ with the interface on; it changes the state of that program. It is not part of the CI, and it was not run for the WebSocket change (the page does not use the stream).
- `nvj_ws_origin_tests` (237 checks, part of `ctest`, added with [ADR 0141](adr/0141-allowed-web-origins-limits-per-person-secret-file-rights-reports-without-secrets-and-a-tls-proxy-check.md)): the list of allowed web origins (how an entry is read, refused and normalised, at most 16, a setting that is not text), the origin rule for a missing, own, listed, wrong, scheme or port different, subdomain, suffix, `null`, `*` and empty origin with and without `Sec-Fetch-Site`, REST answers with and without CORS headers, the preflight, the stream handshake of a listed origin, the lockout that also holds for a listed origin, and a router built with a new token that refuses the old one.
- `scripts/test_collab_ws.py` (161 checks, Python standard library only, about 75 seconds, added at 0.109.0): starts the real program with the interface and the stream on, in its own data folder under a virtual screen, and talks to it over real TCP sockets on the loopback address with its own handshake, accept key, masking and frame building (no code of the program is used). Scenarios: a normal session (handshake with the token header, subprotocol, `hello`, subscribe, a control change and its delta, ping as message and as frame, 16 bit lengths, fragments, resync, closing, a message of exactly 8,192 bytes and one byte more); the `Origin`, `Sec-Fetch-Site` and `Host` rules (a foreign page, another scheme, another port, a longer name, `localhost`, `null`, an empty `Origin`, two `Origin` headers, an old version, a wrong key, another subprotocol, the header set that a proxy of this page sends, and a numeric address of the network card while other devices are not allowed); reconnecting (a full state with a sequence number that goes on, twelve quick connections, two sockets with one token); cut and damaged frames (cut in the middle, byte by byte, 13 protocol violations, each with the expected close code and reason, random bytes, a frame that never ends and the ping timeout of 30 seconds); floods (400 messages, ten invalid ones, 14 sockets from one address, idle sockets and a head that never ends, a request line of 20,000 bytes, 200 handshakes in a fraction of a second); wrong and missing tokens (401, a wrong token in the first message, a token in the address that is not read, the 5 second sign in timeout); and the lockout with a different `X-Forwarded-For` in every request (the header is ignored). It then checks that the token is in no log and in no file of the data folder except `api_token`, that the port is not reachable on the address of the network card of the test machine with *Allow other devices on the network* off and is reachable (with the numeric `Host` accepted and a foreign host name still refused) with it on, and that a start without a token file makes one with 64 hex characters and mode 0600. The scenario `origin-list` (35 checks) starts the program with a list of allowed origins in its settings and sends it the cases of [Allowed web origins](#allowed-web-origins). Usage: `python3 -B scripts/test_collab_ws.py build/NyrexVJ [--only normal,origin,reconnect,cut,flood,wrong-token,lockout,reach,own-token,origin-list] [--output result.json]`. It needs a virtual screen or a display (it starts `xvfb-run` when `DISPLAY` is not set).
- Run once for the first release of the interface: `nvj_api_tests` under AddressSanitizer and UndefinedBehaviorSanitizer and under ThreadSanitizer without a finding; the whole program with `--api-selftest` under ThreadSanitizer: 59 checks passed, and the four warnings all lie inside Mesa's software renderer (`libgallium`, at engine start and window close), none in the code of the interface. Run once for the WebSocket stream: `nvj_ws_tests` (9,091 checks) and `nvj_api_tests` (21,347 checks) under AddressSanitizer and UndefinedBehaviorSanitizer with leak detection (Debug build, `-O1`), without a finding. The self test and the benchmark were not run under a sanitizer, and ThreadSanitizer was not run for the stream.

## What was not tested

**On Windows only the unit tests ran**, in the CI: `nvj_api_tests` passed there (30 of 30 tests), including the real server on loopback sockets with the Winsock code (`tcp_socket_win.cpp`), token generation with `BCryptGenRandom` and the token file. Not run on Windows: `--api-selftest`, the page in a browser, the exclusive port (`SO_EXCLUSIVEADDRUSE`) against a second program, and the rights of the token file. Nothing ran on a real graphics card, next to VRChat or on a show computer, and no phone or tablet was used: the phone layout was checked at 390 pixels wide in desktop Chrome. `Allow other devices` was tested for what is bound (`127.0.0.1` when off, and at 0.109.0 the address of the network card of the test container with the switch off and on) but never with a second computer on a network, and no firewall was involved. Touch behaviour of the sliders is untested. The Chrome check used Chrome only; Firefox and Safari were not tried. Slow or lossy networks were not simulated. The flood measurement is explained above. The token file on Windows has the rights of the profile folder and they were not checked there. Long runs (hours) with a client polling were not done.

`scripts/test_collab_tls.py` (51 checks, Python standard library and `openssl`, a few seconds): HTTPS and `wss://` through a TLS stand-in written in Python in front of the real program, as described in the section on a TLS proxy above, and collaboration through the same kind of stand-in (see [COLLAB.md](COLLAB.md)); it exits with 77 when a prerequisite is missing.

**The WebSocket stream was not tested** with the WebSocket client of a browser, with a library of an app, with a reverse proxy that somebody else wrote (nginx, Caddy), or from a second computer. Besides the client in `src/control/ws_client.cpp`, which is written against the standard and was checked only against the known values of the standard (the accept key) and against the server, the stream was run at 0.109.0 against one independently written client, `scripts/test_collab_ws.py`; it is the work of the same author and was written from the same reading of the standard, so it can share a misreading with the program, and it is not a browser. There is no TLS in the program: `wss://` was tested only through the stand-in proxy of `scripts/test_collab_tls.py` with a certificate that the script made, never through nginx, Caddy or a browser, and a browser page of a listed origin was not tried (`M-WS-6`). The unit tests of the stream run in the Windows CI, but the self test, the benchmark and the settings page were not run on Windows. The frame times come from a software renderer on two cores that the load generators share, one run per phase, so they do not say what the stream costs on a computer with a graphics card; no CPU share of the server alone, no memory and no video memory were measured. The longest test of the stream runs 25 seconds: no run of hours, so slow growth in memory or in the connection table would not have shown. A slow or lossy network was not simulated; the slow client of the tests is a client that stops reading on a fast loopback connection. The window of the program with the new settings and the field **Allowed web origins** was not clicked through by a person, and the rights of `api_token` on Windows are neither checked nor changed. ThreadSanitizer was not run on the stream.
