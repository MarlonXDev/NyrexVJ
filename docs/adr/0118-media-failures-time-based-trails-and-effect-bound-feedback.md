# ADR 0118: A video file that is cut short fails or says so, Trails and Hue Feedback get an optional fade by time, a feedback picture belongs to the effect that made it, and HDR to SDR is on in a new installation

- **Status:** Accepted for the end-of-file judgement of the video decoder (a failure when no picture can be read, a note when only a part can), for the optional setting `feedbackRateIndependent` (off by default, written only when on), for the feedback picture that is released when its effect changes, for the Undo and Redo tooltips, and for the default of `hdrToSdr` in a new installation. The six items in "Open decisions" are proposals for the maintainer and are **not** accepted.
- **Date:** 2026-12-04
- **Owners:** Maintainers (pending assignment)
- **Related:** [MEDIA.md](../MEDIA.md), [COLOR.md](../COLOR.md), [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) (KI-1, KI-8, KI-33, KI-34, KI-39), [TESTING.md](../TESTING.md), [ADR 0060](0060-gpu-feedback-lab-budget-pool-freeze-reset-and-feedback-effects.md), [ADR 0089](0089-live-stability-matrix-4k-composition-and-schedule-drift.md), [ADR 0090](0090-project-undo-in-parts-clipboard-effect-order-and-shortcut-presets.md), [ADR 0096](0096-decoder-graphics-card-choice-and-failure-reasons.md), [ADR 0111](0111-hdr-metadata-from-the-video-file.md)

## Context
State of the working tree at 0.107.0, read in `src/media/video_decoder.cpp`, `src/media/media_player.cpp`, `src/render/engine.cpp`, `src/render/effect_library.cpp`, `src/render/effects_extra.cpp`, `src/core/settings.cpp`, `src/app/app.cpp` and the tests that name them. Five entries of [KNOWN_ISSUES.md](../KNOWN_ISSUES.md) were looked at again.

- **KI-1, a video that is cut short.** At the end of the file the decoder started the file again, whatever it had read. With no readable picture the layer stayed empty and the decoder went round the file again and again without a message; HAP files had their own copy of that loop. A read error and the normal end of the file were the same thing to it.
- **KI-8, HDR to SDR.** The option `hdrToSdr` was off in every installation, so a person who starts the program for the first time sees HDR videos flat. The hint in the Clip window (option off, processor conversion, HAP) was delivered with ADR 0111 and is not changed here.
- **KI-33, Trails and Hue Feedback.** Both multiply the previous picture by a fixed number on every frame, so the trails are four times shorter at 144 than at 60 frames per second. The four newer feedback effects fade by time. The code of Trails and Hue Feedback is guarded: `tests/test_feedback.cpp` holds the hash of both bodies and `--shader-selftest` documents the numbers, so an old show must keep its look unless the person asks for another one (ADR 0089, question 1).
- **KI-34, effects that move.** A feedback picture belonged to the number of the slot in the chain of a layer. Moving Trails from slot 1 to slot 3 left the old picture in slot 3 under whatever effect sat there. The Edit menu did not say what Undo covers.
- **KI-39, hardware decoding.** Only checked again.
- **What cannot be shown here.** A graphics card, a real hardware decoder, Windows at run time, a real damaged download, a screen at 144 Hz.

### Function matrix (before and after)

| Function | Before | After | Code |
| --- | --- | --- | --- |
| End of a file with no picture read (forward play, also HAP) | the file was started again, no message | the decoder fails with "the file is cut short or damaged, no picture could be read", the clip is marked failed | `onFileEnd` in `src/media/video_decoder.cpp` |
| End of a file that gave pictures but stopped early | started again, no message | plays what is there, a note in the Video monitor and one log line | `onFileEnd`, `setNotice`, `VideoStatus::notice` |
| Read error that is not the end of the file | not counted | counted (`readErrors`), the text of the last one goes to the log | `noteReadResult` |
| `hdrToSdr` in a new installation | off | on | `settingsFileExists`, `applyNewInstallDefaults` |
| `hdrToSdr` with an existing `settings.json` | off | unchanged: off unless the file says true | `src/core/settings.cpp` |
| Trails and Hue Feedback | fade by a number per frame | the same by default; with `feedbackRateIndependent` they fade by time | `EffectDef::rateBody`, `effectFragmentSource` |
| Feedback picture after an effect is moved or replaced | stayed in the slot | released, the effect starts empty | `FeedbackTarget::effect`, `Engine::runChain` |
| Undo and Redo tooltips | none | name what is covered and what is not | `src/app/app.cpp` |
| Undo for mappings, presets, library, settings | not recorded | not recorded, see "Open decisions" | none |

## Decision
1. **The end of the file is judged in one place.** `onFileEnd` is called where the decoder meets the end in forward play (the receive loop, the draining of the decoder, and the HAP packet loop). The decoder counts the pictures of the current pass and the pictures of the whole run. No picture in the whole run: `fail(...)` with the text above, after a log line with the path and the last read error. A pass with no picture after earlier pictures (the file shrank or the drive went away while it played): the decoder keeps going, raises the note and waits 50 ms before the next pass, so a file that comes back is picked up. A pass that gave pictures: the last picture time plus one frame period is compared with the length of the stream (the stream duration, or the frame count over the frame rate); when it ends earlier than the length minus the largest of 0.15 seconds, three frame periods and 5 percent of the length, the note is raised. Reverse play and the collecting mode that reverse play uses are not judged, and neither is the end of a range that the person set (`admit` calls `onEnd`, not `onFileEnd`).
2. **A failure goes the way every failure of a decoder goes.** `fail()` sets the reason, `media_player.cpp` turns it into `MediaState::Failed`, and `Engine::playingFaults` counts it. Nothing new was built for that; the message text is new. (The way back to the processor when a graphics card decoder fails is unchanged.)
3. **A read error is not the end of the file.** `noteReadResult` counts every result of `av_read_frame` that is not the end-of-file code and keeps the text from `av_strerror`. The count is `VideoStatus::readErrors`, the text is only in the log. A read error alone does not stop a video.
4. **The note is a status string, not a state.** `VideoStatus::notice` holds one line; the Video monitor (Settings, Performance, Videos) draws it in the warning colour and translates it with `trMessage`. It is set once per file (the log line too) and cleared when the next file is opened.
5. **The test files.** The cut copies of `test_h264.mp4` and of a HAP file are made inside `testMediaOutage`. `test_hap.mov` has its index at the end, so a cut copy of it is refused when it is opened, as a cut H.264 copy with the index at the end would be. `tests/data/test_hap_faststart.mov` (7,772 bytes, made with `ffmpeg -c copy -movflags +faststart` from `test_hap.mov`) has the index in front and gives a cut copy that opens. The live shrinking of an open file is checked only for "does not fail and still gives a picture", because the I/O layer of FFmpeg holds a small file in its buffer and the end is not seen.
6. **`hdrToSdr` follows the new-installation rule in one place.** `app.cpp` asks `settingsFileExists()` before `recoverInterfaceFiles` can move a damaged file, so a damaged `settings.json` counts as existing. When there is none, `applyNewInstallDefaults` sets `hdrToSdr` to true. The writer is unchanged (the key is written only when true) and a file without the key loads as false, so the rule is a property of the first start and nothing else.
7. **The time based fade is a second source text of the same effect.** `EffectDef::rateBody` holds the alternative body of Trails and of Hue Feedback; `effectFragmentSource(index, rateIndependent)` assembles the shader from the body or the alternative. The engine builds the program of the chosen variant and rebuilds the two effect programs when the setting changes (`setFeedbackRateIndependent` calls `reloadNodeEffects`); `prepareAll` compiles the other variant as well, so `--check-shaders` covers both and names a broken one as "frame rate independent variant". The original body is not touched, so the frozen hash, the documented numbers and every old show stay as they were. The alternative reads the time of the frame (`uDelta`) as a rate against 60 frames per second, `fbRate()` (clamped to 0 to 6, and set to exactly 1 within 0.002 of 1/60 second). Every per-frame factor `f` becomes `f` to the power of the rate, the rotation and the colour drift are multiplied by the rate, and a rate of 0 (paused) leaves the picture alone. At a rate of exactly 1 the helper returns the factor itself, so the picture at 60 frames per second is the same bit for bit.
8. **Above 60 frames per second the alternative rounds with a small noise.** The feedback buffer holds 8 bit. A factor close to 1 per frame (0.9937 at 144 frames per second for Trails) rounds back to the same value from a grey of about 79 downward, and the trail stops fading. `fbSettle` rounds stochastically when the rate is between 0 and 0.999, which is only above 60 frames per second. Below that, and at exactly 60, the rounding is the one of the original. The noise is one level per frame, and because the picture feeds back it adds up in a fading trail: at the grey of the test the pixels of a block differ by a standard deviation of 3.4 levels (Trails) and 1.1 levels (Hue Feedback), while the mean of the block is right.
9. **A feedback picture knows the effect that made it.** `FeedbackTarget::effect` is set when the picture is acquired and compared in `runChain`. When the effect of the slot differs, the picture is released and the effect starts with an empty one, the same as after Reset feedback. A slot whose effect did not change keeps its picture; the engine part is `FeedbackTarget` and `runChain` only.
10. **The tooltips say what Undo covers.** Undo and Redo in the Edit menu name the parts that are covered (master, layers, cells, effects, groups, LFOs, decks) and the parts that are not (MIDI, OSC and DMX mappings, presets, the library, the program settings), and that the history is gone when the program closes. The text is new in all seven languages.

## Alternatives considered
- **Change the body of Trails and Hue Feedback for everyone.** It would end KI-33 in one step and break the hash guard and every show that was tuned by eye at 60 frames per second. Not chosen; the default of the switch is an open decision.
- **A time constant slider for the two effects.** It needs a new parameter in every saved show and a mapping from the old slider values. The switch keeps the sliders as they are.
- **Round stochastically at every frame rate.** It is simpler, but the picture at 60 frames per second would no longer match the old effect, and the test that holds the two equal could not exist.
- **Fail a file when the end comes after only a part of the pictures.** A file that is still being copied, or on a drive that comes back, would be given up too early, and the limits cannot be right for every codec. A note is honest and does not stop a show.
- **Fail a pass with no picture after earlier pictures.** The same objection. The decoder waits 50 ms and tries again.
- **Count the end-of-file code as a read error.** Then every normal loop would count one.
- **Make `hdrToSdr` on for every installation.** A show that exists would change its look after an update. Only a new installation has no look to keep.
- **Copy the feedback picture along when an effect is moved.** It needs a copy per move and keeps a picture that was made by another effect chain order. An empty picture is what Reset feedback gives and is easy to explain.
- **Record mappings and presets in the history.** It is a change of the history model with its own tests and a decision about what a step is. Not started.

## Measured
Linux x86-64 container, software OpenGL (Mesa llvmpipe 4.5), a virtual screen, no graphics card, FFmpeg 8.1 libraries loaded, 2026-12-04, one run per row.

| What | Result |
| --- | --- |
| `nvj_media_tests` with `NYREXVJ_REQUIRE_VIDEO=1` | 1,478 checks, 0 failed |
| H.264 file cut to 50 percent | 16 pictures, no failure, the note "the file is cut short or damaged, only part of it can be read", 0 read errors |
| H.264 file cut to 10 percent | fails after 0.010 s with "the file is cut short or damaged, no picture could be read", no picture, 0 read errors |
| HAP file (`test_hap_faststart.mov`) cut to 50 percent | 4 pictures, no failure, the same note, 0 read errors |
| HAP file cut to 10 percent | fails after 0.010 s with the same text as H.264, 0 read errors |
| Healthy H.264, HAP and 10 bit HEVC files | no failure, no note, 0 read errors |
| An empty file | refused when it is opened, with a message (as before) |
| `nvj_feedback_tests` | 4,375 checks, 0 failed: the setting with damaged and extreme input and the default staying out of the file, the two source texts and the guarded original |
| `nvj_color_tests` | 446,039 checks, 0 failed: no `settings.json` gives `hdrToSdr` on, a file without the key gives it off, a file with the key false stays off, a file that was saved with it on stays on |
| `--check-shaders` | all shaders compiled, 140 node graphs compiled, 0 failed, with both variants of Trails and Hue Feedback compiled |
| `--shader-selftest` (own data folder and own temporary folder, 960x540) | 433 checks, 0 failed, exit 0. Two older checks of the memory budget (`feedback_four_layers_without_a_limit`, `feedback_budget_is_kept`) had failed in the same run because the Slit Scan checks raise the counter of refused buffers earlier in the run; they now compare the counter with its value before the step |
| `--color-selftest tests/data` | 78 checks, 0 failed |
| Trails after one second of black from a grey of 204 | frame based (switch off): 131 at 30, 85 at 60, 33 at 144 frames per second; by time (switch on): 81, 85, 82 (the mean of a block of 41 x 41 pixels, because single pixels differ at 144 frames per second) |
| Hue Feedback, same setup | frame based: 149, 85, 27; by time: 86, 85, 86 |
| Noise of the rounding at 144 frames per second | the pixels of the 41 x 41 block differ by a standard deviation of 3.4 levels for Trails and 1.1 levels for Hue Feedback; one pixel read in two runs gave 87 and 92 for Trails, which is why the check takes the mean of a block |
| Picture at 60 frames per second, switch on against switch off | 0 of 2,073,600 values differ for Trails (zoom and rotation, 20 frames of a bar and 40 of black) and for Hue Feedback (zoom, hue drift, no twist because the twist reads the clock) |
| Paused for three seconds with the switch on | the picture holds (198 for Trails, 246 for Hue Feedback) |
| Feedback set to 0 with the switch on | no trail three frames after the cut at 144 frames per second |
| Trails with the switch on, eight seconds after the cut at 144 frames per second | black; the frame based fade stops at about 33 |
| Trails moved from slot 1 to slot 3 over a Time Echo | the first and the third picture after the move are black; a slot that did not change keeps its picture (203 three frames after a cut from 204) |
| An effect replaced in its slot (Hue Feedback where Trails ran) | the first picture is black |

## Not tested
- A real graphics card and a screen at 144 Hz: every picture above was made on a software renderer at frame times that the test sets, not at the rate of a real display.
- Real damaged files: a download that stopped, a file with a hole in the middle, a drive that went away while a file played, and files of other codecs than H.264 and HAP. The limits for the note were set by reasoning, not by a collection of real files.
- Hardware decoding (`M-FF-7` in [TESTING.md](../TESTING.md) stays open); KI-39 stays "not confirmed".
- Windows at run time; the code has no Windows-only branch and uses no path conversion into a string, but none of it was run on Windows.
- How the new switch, the orange note and the new tooltips look on a screen: they were compiled and their texts checked in all seven languages, not seen in a screenshot.
- The first start of the program itself with an empty data folder. `nvj_color_tests` checks the two functions that `app.cpp` calls, and the order of the calls was read, not run.
- A show that was built at 144 or 30 frames per second, played with the switch on.

## Consequences
- Positive: a file that is cut short is no longer silent; a failure shows in the clip panel and the log and counts as a failure of the layer; a new installation shows HDR videos tone mapped; the trails can be made to last the same time at any frame rate; a moved feedback effect starts clean; the Edit menu says what Undo does.
- Negative: the note for a file that ends early is a judgement with limits that no real file collection backs yet, so a file that is short by design (a stream whose declared length is wrong) may carry a note that does not matter; above 60 frames per second the time based fade carries a noise of the rounding that builds up in a fading trail, to about 3 levels between pixels at the grey of the test; the program carries two source texts for two effects, which must be kept in step when one of them is changed; one more binary test file (7.8 kB) is in the repository.
- Neutral: `settings.json` gets the key `feedbackRateIndependent` only when it is true, and older programs ignore it; no project or venue file changed; no library was added; the settings key `hdrToSdr` and the way it is written did not change.

## Open decisions
For the maintainer. None of these was built or changed beyond what is written above.

1. **The default of the fade by time** (the open question 1 of ADR 0089). The switch is off, so every existing show keeps its look. The options are: off for everyone, on for a new installation only (as `hdrToSdr` now), or on for everyone with a note in the first start after the update. This ADR chose the first.
2. **The noise above 60 frames per second.** It keeps a trail from stopping at a grey of about 79 and costs the bit identity above 60 frames per second (at 60 frames per second the pictures are those of the original, and below that the rounding is the original rounding). The alternative is exact rounding with a trail that stops short at high frame rates.
3. **`hdrToSdr` for existing installations.** It stays off for a `settings.json` without the key. The options are to ask once at the first start after the update, to show a line in the Clip window of the first HDR video, or to leave it.
4. **The limits for the note on a file that ends early.** 0.15 seconds, three frame periods and 5 percent of the stream length (the largest of the three). They should be checked against real downloads and real camera files.
5. **A pass with no picture after earlier pictures.** The decoder tries again every 50 ms for as long as the clip is played, with the note on. The alternative is to fail after a number of empty passes, which would end a show element when a drive comes back late.
6. **Undo for mappings, presets and the library.** A step for them needs a decision about what a step is and about the size of a mapping profile in the history.
