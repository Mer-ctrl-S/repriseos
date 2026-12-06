# Sound

Up to 32 sounds can be loaded at once. Up to 8 of them play together over the music. When all 8 play, a new sound takes the oldest voice. The host resamples them to the output rate. It takes 8-bit signed or 16-bit little-endian PCM, 1 or 2 channels, `EAPP_SOUND_RATE_MIN` to `EAPP_SOUND_RATE_MAX` Hz (8000 to 48000).

| Call | |
|---|---|
| `eapp_sound_load(path)` | Loads a WAV file of the package in plain PCM (format 1). Returns NULL when the file is missing or is not a plain PCM WAV in range, when 32 sounds exist, or when the heap is full. 8-bit WAV samples are converted to signed on load. The sound keeps its own copy |
| `eapp_sound_create(pcm, bytes, rate, channels, bits)` | Plays from a buffer of the app. Keep the buffer valid until the sound is freed. Keep it valid also until every sound naming it as `next` is freed. Other formats return NULL |
| `eapp_sound_play` | Starts from the beginning. A sound that is playing restarts |
| `eapp_sound_stop`, `pause`, `resume` | Stop, pause or resume the sound. `eapp_sound_playing` returns 0 for a paused sound |
| `eapp_sound_playing`, `eapp_sound_position` | Whether a voice renders the sound, and the frames played of the current pass |
| `eapp_sound_free` | Frees the sound. It stops the sound unless another sound names it as `next` |

Sounds left at shutdown are stopped and freed. Ship WAVs through `FILES`. `sox in.wav -r 22050 -c 1 -b 16 out.wav` converts a file.

## Setters

The setters pass values to the host as given. Keep them within the ranges below.

| Setter | Range | Default |
|---|---|---|
| `set_volume` | 0 to `EAPP_SOUND_VOLUME_MAX` | `EAPP_SOUND_VOLUME_MAX` |
| `set_pan` | -`EAPP_SOUND_PAN_MAX` to `EAPP_SOUND_PAN_MAX` | 0 |
| `set_speed` | `EAPP_SOUND_SPEED_MIN` to `EAPP_SOUND_SPEED_MAX` per mille (500 to 2000) | 1000 |
| `set_play_count` | 0 loops until stopped | 1 |
| `set_lead_in_ms`, `set_tail_ms` | Silence before and after | 0 |
| `set_next` | A sound that plays after this one and its tail | none |
| `set_music_duck(sound, level, ms)` | The music fades to `level` over `ms` of silence before the sound. It comes back after the sound. 0 ms leaves the music alone | off |

A `next` link stays set. A freed `next` sound keeps playing in its turn until every sound naming it is freed.

## Streams

A stream plays PCM the app produces as it runs, such as an emulator's sound chip. It holds one of the 32 sounds until freed. It holds a voice while it plays. As the oldest voice, the stream's voice is the first one taken.

| Call | |
|---|---|
| `eapp_sound_stream_create(rate, channels, bits, frames)` | A ring of `frames` frames in the formats above, at least 50 ms (`rate / 20` frames) |
| `eapp_sound_stream_space` | Returns the frames the next write can take |
| `eapp_sound_stream_write(stream, pcm, frames)` | Copies up to `frames` frames and returns the frames taken |
| `eapp_sound_stream_set_volume` | As `eapp_sound_set_volume` |
| `eapp_sound_stream_free` | Stops and frees the stream |

Playback starts once half the ring holds samples. Write in every frame callback. A late write leaves a gap of silence. Writing then resumes at the play position. Size the ring for a few callbacks, such as 4,096 frames (186 ms at 22,050 Hz). When another sound takes the stream's voice, the stream starts over at the next write or space call.
