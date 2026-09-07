"""
Synthesize the Light Warrior music and ambience loops (pure-python WAV
generation), import them as looping SoundWaves, and save.

Loops are seamless: every oscillator frequency is quantized to an integer
number of cycles over the loop length, and no one-shot bell tail crosses the
loop boundary.

Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import math
import os
import random
import struct
import wave

import unreal

PROJECT_ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
OUT_DIR = os.path.join(PROJECT_ROOT, "assets", "generated", "audio", "music")
UE_DESTINATION = "/Game/LightWarrior/Audio/Music"
SAMPLE_RATE = 44100


def quantize(freq, loop_seconds):
    """Snap a frequency to a whole number of cycles per loop."""
    return max(1.0, round(freq * loop_seconds)) / loop_seconds


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SAMPLE_RATE)
        frames = bytearray()
        for s in samples:
            frames += struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767))
        w.writeframes(bytes(frames))


def make_music(loop_seconds=32.0):
    n = int(loop_seconds * SAMPLE_RATE)
    samples = [0.0] * n

    # Noble four-chord cycle (8s per chord): Am -> F -> C -> G, voiced low.
    chords = [
        [110.0, 130.81, 164.81],  # A2 C3 E3
        [87.31, 110.0, 130.81],   # F2 A2 C3
        [130.81, 164.81, 196.0],  # C3 E3 G3
        [98.0, 123.47, 146.83],   # G2 B2 D3
    ]
    seg = n // 4
    for c, chord in enumerate(chords):
        for note in chord:
            f = quantize(note, loop_seconds)
            f2 = quantize(note * 2.0, loop_seconds)
            for i in range(seg):
                idx = c * seg + i
                t = idx / SAMPLE_RATE
                local = i / seg
                env = math.sin(math.pi * min(1.0, local * 1.02)) ** 0.8  # slow swell per chord
                pad = math.sin(2 * math.pi * f * t) * 0.11 + math.sin(2 * math.pi * f2 * t) * 0.035
                samples[idx] += pad * env

    # Bell arpeggio on a pentatonic set; tails end before the loop point.
    rng = random.Random(7)
    bell_notes = [440.0, 523.25, 659.25, 783.99, 880.0]
    t_cursor = 1.0
    while t_cursor < loop_seconds - 4.0:
        note = quantize(rng.choice(bell_notes), loop_seconds)
        start = int(t_cursor * SAMPLE_RATE)
        dur = int(2.4 * SAMPLE_RATE)
        for i in range(min(dur, n - start)):
            t = i / SAMPLE_RATE
            env = math.exp(-t * 2.6)
            bell = (math.sin(2 * math.pi * note * t) + 0.4 * math.sin(2 * math.pi * note * 2.76 * t)) * env
            samples[start + i] += bell * 0.055
        t_cursor += rng.choice([1.5, 2.0, 2.5])

    return [s * 0.85 for s in samples]


def make_ambience(loop_seconds=24.0):
    n = int(loop_seconds * SAMPLE_RATE)
    rng = random.Random(13)
    samples = [0.0] * n

    # Wind: heavily smoothed noise with a slow periodic swell.
    smooth = 0.0
    for i in range(n):
        t = i / SAMPLE_RATE
        smooth += ((rng.random() * 2.0 - 1.0) - smooth) * 0.006
        lfo = 0.6 + 0.4 * math.sin(2 * math.pi * t / loop_seconds * 2.0)
        samples[i] = smooth * 2.2 * lfo * 0.5

    # Sub drone at A1, quantized for a clean loop.
    f = quantize(55.0, loop_seconds)
    for i in range(n):
        t = i / SAMPLE_RATE
        samples[i] += math.sin(2 * math.pi * f * t) * 0.10

    return [s * 0.8 for s in samples]


def import_looping_wav(path, asset_name):
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = UE_DESTINATION
    task.automated = True
    task.save = False
    task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    if not task.imported_object_paths:
        raise RuntimeError(f"Import failed: {path}")
    asset_path = list(task.imported_object_paths)[0]
    wave_asset = unreal.EditorAssetLibrary.load_asset(asset_path)
    wave_asset.set_editor_property("looping", True)
    unreal.EditorAssetLibrary.save_asset(asset_path)
    unreal.log(f"MUSIC imported {asset_path} looping=1")


music_path = os.path.join(OUT_DIR, "lw_music_loop.wav")
ambience_path = os.path.join(OUT_DIR, "lw_ambience_loop.wav")
unreal.log("MUSIC synthesizing...")
write_wav(music_path, make_music())
write_wav(ambience_path, make_ambience())
import_looping_wav(music_path, "lw_music_loop")
import_looping_wav(ambience_path, "lw_ambience_loop")
unreal.log("MUSIC_DONE")
