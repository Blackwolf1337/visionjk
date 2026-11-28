#!/usr/bin/env python3
"""Cuts the notes of the four instruments of issue #21 (cgame/toys/cg_music.c) out of recorded samples, into
assets/japlus_client/sound/vision/toys/note_<instrument>_<n>.wav as 22050 Hz mono WAV like the other sounds of the toys.
Ten notes each, a major pentatonic scale over two octaves from C4: C4 D4 E4 G4 A4 C5 D5 E5 G5 A5 (n 1 is C4). A note
that was not recorded is the nearest recorded one made higher or lower (played faster or slower, at most 3 semitones).
All 40 notes are made equally loud (EBU R128 loudness of their first 0.8 seconds), none with a peak above -3 dB.

The source, CC0, nothing else is used:
  The Versilian Community Sample Library (VCSL), Versilian Studios, CC0 1.0 (LICENSE and README of the repository),
  https://github.com/sgossner/VCSL
    piano   Grand Piano, Steinway B, without pedal, close microphone
    harp    Folk Harp (VCSL has no guitar, the harp is the nearest plucked string)
    bells   Hand Chimes
    recorder Baroque Tenor Recorder, held notes (VCSL has no flute)
  The harp, the chimes and the recorder are named an octave below the pitch they sound at (their C4 sounds as C5).

usage: tools/toys/instruments.py <folder>   (the folder gets the downloads in vcsl/; files that are there are used again)
Needs curl and ffmpeg.
"""
import os
import subprocess
import sys
import urllib.parse

from cc0_sounds import OUT, duration, finish, peak_db

VCSL = 'https://raw.githubusercontent.com/sgossner/VCSL/master/'

# the notes asked for, as MIDI keys: C4 D4 E4 G4 A4 C5 D5 E5 G5 A5
SCALE = ( 60, 62, 64, 67, 69, 72, 74, 76, 79, 81 )
NAMES = { 'C': 0, 'C#': 1, 'D': 2, 'D#': 3, 'E': 4, 'F': 5, 'F#': 6, 'G': 7, 'G#': 8, 'A': 9, 'A#': 10, 'B': 11 }

# how loud every note is (LUFS of its first LOUDSECS seconds) and the highest its peak may be (dB); a note that cannot be
# that loud below the peak stays at the peak
LOUDNESS = -18.0
LOUDSECS = 0.8
PEAK = -3.0

# the instrument, its folder in VCSL, its file names, how many semitones it sounds above its names, the recorded note
# taken for each note of the scale (with the velocity layer where the file names have one; the layers that sound
# closest in loudness to their neighbours), how long a note is and how long it fades out at the end (seconds), and how
# far below the peak the attack starts (dB; the recorder starts with a breath before its tone)
INSTRUMENTS = (
	( 'piano', 'Chordophones/Zithers/Grand Piano, Steinway B/NoSus', 'JHPiano_NoSus_Close_%s_rr1.wav', 0,
		( 'C4_vl3', 'D4_vl3', 'E4_vl3', 'G#4_vl3', 'A#4_vl3', 'C5_vl2', 'D5_vl3', 'E5_vl3', 'G#5_vl3', 'A#5_vl3' ), 2.5, 0.5, -40 ),
	( 'harp', 'Chordophones/Composite Chordophones/Folk Harp', 'EWHarp_Normal_%s_RR1.wav', 12,
		( 'C3_v3', 'D3_v3', 'E3_v3', 'F#3_v3', 'A#3_v2', 'A#3_v2', 'D4_v2', 'E4_v2', 'F#4_v2', 'A#4_v3' ), 2.5, 0.5, -40 ),
	( 'bells', 'Idiophones/Struck Idiophones/Hand Chimes', 'sus_%s_r01_main.wav', 12,
		( 'C3', 'D3', 'E3', 'G#3', 'A#3', 'C4', 'D4', 'E4', 'F#4', 'G#4' ), 2.5, 0.7, -40 ),
	( 'recorder', 'Aerophones/Edge-blown Aerophones/Baroque Tenor Recorder/Sustain', 'TenRecorder_Sus_%s_rr1_Main.wav', 12,
		( 'C3', 'D3', 'E3', 'G#3', 'A#3', 'C4', 'D4', 'E4', 'G#4', 'A4' ), 1.5, 0.4, -20 ),
)


def midi( note ):
	note = note.split( '_' )[0]
	return NAMES[note[:-1]] + 12 * ( int( note[-1] ) + 1 )


def fetch( folder, path ):
	local = os.path.join( folder, 'vcsl', path )
	if not os.path.exists( local ):
		os.makedirs( os.path.dirname( local ), exist_ok=True )
		subprocess.run( [ 'curl', '-sSLf', '-A', 'Mozilla/5.0', '-o', local, VCSL + urllib.parse.quote( path ) ], check=True )
	return local


def rate( path ):
	return int( subprocess.run( [ 'ffprobe', '-v', 'error', '-select_streams', 'a:0', '-show_entries', 'stream=sample_rate',
		'-of', 'csv=p=0', path ], capture_output=True, text=True ).stdout )


def loudness( path ):
	out = subprocess.run( [ 'ffmpeg', '-hide_banner', '-nostats', '-i', path, '-af', 'atrim=end=%f,ebur128' % LOUDSECS,
		'-f', 'null', '-' ], capture_output=True, text=True ).stderr
	return float( [ l for l in out.splitlines() if l.strip().startswith( 'I:' ) ][-1].split()[1] )


def note( folder, name, n, src, shift, length, fade, gate ):
	"""One note: the recording made shift semitones higher, its silence before the attack cut away, length seconds of it
	with a fade at the end, as loud as the others"""
	sr = rate( src )
	tmp = os.path.join( folder, '%s_%d.tmp.wav' % ( name, n ) )
	# brought to a peak of 0 dB first, so the silence before the attack is found the same way in every recording
	chain = ( 'aformat=channel_layouts=mono,volume=%fdB,' % -peak_db( src ) +
		'asetrate=%f,aresample=44100,' % ( sr * 2 ** ( shift / 12.0 ) ) +
		'silenceremove=start_periods=1:start_threshold=%ddB:start_silence=0.003:detection=peak,' % gate +
		'atrim=end=%f,aresample=22050' % length )
	subprocess.run( [ 'ffmpeg', '-v', 'error', '-y', '-i', src, '-af', chain, tmp ], check=True )
	dur = duration( tmp )
	fade = min( fade, dur * 0.5 )
	peak = peak_db( tmp )
	finish( tmp, 'note_%s_%d' % ( name, n ), 'afade=t=in:d=0.003,afade=t=out:st=%f:d=%f' % ( dur - fade, fade ),
		min( PEAK, peak + LOUDNESS - loudness( tmp ) ) )


def main():
	if len( sys.argv ) != 2:
		print( __doc__ )
		sys.exit( 1 )
	folder = os.path.abspath( sys.argv[1] )
	os.makedirs( folder, exist_ok=True )
	os.makedirs( OUT, exist_ok=True )
	for name, path, pattern, offset, sources, length, fade, gate in INSTRUMENTS:
		for n, ( key, source ) in enumerate( zip( SCALE, sources ), 1 ):
			shift = key - ( midi( source ) + offset )
			if abs( shift ) > 3:
				sys.exit( '%s %d: %s is %d semitones away' % ( name, n, source, shift ) )
			src = fetch( folder, path + '/' + pattern % source )
			note( folder, name, n, src, shift, length, fade, gate )


if __name__ == '__main__':
	main()
