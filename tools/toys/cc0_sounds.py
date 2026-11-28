#!/usr/bin/env python3
"""Cuts the sounds of the fireworks, the confetti cannon, the balloon, the sparkler, the flashlight, the campfire, the
glow sticks, the candles and the lanterns (issue #21, cgame/toys/cg_fireworks.c, cg_flashlight.c, cg_campfire.c) out of
recordings that are free to use, into assets/japlus_client/sound/vision/toys as 22050 Hz mono WAV like the other sounds
of the toys. The notes of the instruments are made by tools/toys/instruments.py.

The sources, all public domain or CC0, nothing else is used:
  Fireworks.ogg        Stephan (pdsounds.org), public domain, https://commons.wikimedia.org/wiki/File:Fireworks.ogg
  25-CC0-bang-sfx.zip  rubberduck, CC0, https://opengameart.org/node/92774
  balloon_pop_0.ogg    AntumDeluge, CC0, https://opengameart.org/content/balloon-sounds
  fire-1.wav           AntumDeluge, CC0, https://opengameart.org/content/fire-crackling
  UI_SFX_Set.zip       Kenney (www.kenney.nl), CC0, https://opengameart.org/content/51-ui-sound-effects-buttons-switches-and-clicks
  fire.wav             PagDev, CC0, https://opengameart.org/content/fireplace-sound-loop
  ignition.flac        qubodup, CC0, https://opengameart.org/content/flare-ignition (a match struck, recorded by him)
  100-CC0-wood-metal-SFX.zip    rubberduck, CC0, https://opengameart.org/content/100-cc0-metal-and-wood-sfx
  sfx_breaking_and_falling.zip  rubberduck, CC0, https://opengameart.org/content/75-cc0-breaking-falling-hit-sfx
  legit_audio_fire_staff_-_free_0.zip  LEGIT Audio, CC0, https://opengameart.org/content/fire-staff-sound-effects

usage: tools/toys/cc0_sounds.py <folder>   (the folder gets the downloads; files that are there are used again)
Needs curl, unzip and ffmpeg.
"""
import os
import subprocess
import sys

HERE = os.path.dirname( os.path.abspath( __file__ ) )
OUT = os.path.normpath( os.path.join( HERE, '..', '..', 'assets', 'japlus_client', 'sound', 'vision', 'toys' ) )

SOURCES = {
	'Fireworks.ogg': 'https://upload.wikimedia.org/wikipedia/commons/7/71/Fireworks.ogg',
	'25-CC0-bang-sfx.zip': 'https://opengameart.org/sites/default/files/25-CC0-bang-sfx.zip',
	'balloon_pop_0.ogg': 'https://opengameart.org/sites/default/files/balloon_pop_0.ogg',
	'fire-1.wav': 'https://opengameart.org/sites/default/files/fire-1.wav',
	'UI_SFX_Set.zip': 'https://opengameart.org/sites/default/files/UI_SFX_Set.zip',
	'fire.wav': 'https://opengameart.org/sites/default/files/fire.wav',
	'ignition.flac': 'https://opengameart.org/sites/default/files/ignition.flac',
	'100-CC0-wood-metal-SFX.zip': 'https://opengameart.org/sites/default/files/100-CC0-wood-metal-SFX.zip',
	'sfx_breaking_and_falling.zip': 'https://opengameart.org/sites/default/files/sfx_breaking_and_falling.zip',
	'legit_audio_fire_staff_-_free_0.zip': 'https://opengameart.org/sites/default/files/legit_audio_fire_staff_-_free_0.zip',
}

# the archives and the folder each is unpacked into
UNZIP = {
	'25-CC0-bang-sfx.zip': 'bang',
	'UI_SFX_Set.zip': 'ui',
	'100-CC0-wood-metal-SFX.zip': 'woodmetal',
	'sfx_breaking_and_falling.zip': 'bfh',
	'legit_audio_fire_staff_-_free_0.zip': 'firestaff',
}
FIRESTAFF = 'firestaff/LEGIT Audio_FIRE STAFF - FREE/Wavs/LEGIT_FIR_Fire_Staff %d-Audio.wav'

# the sound, its source, where it starts and how long it is (seconds, None: all of it), and what is done to it
# (an ffmpeg audio filter after the cut; every sound ends with a short fade and is made as loud as asked, in dB of its
# peak)
CUTS = (
	# a rocket goes up: the thump of the mortar and its rise, or the whistle of one that whistles
	( 'firework_launch1', 'bang/shot_02.ogg', 0.0, None, 'highpass=f=120,aecho=0.6:0.4:60:0.25', -6 ),
	( 'firework_launch2', 'bang/cannon_03.ogg', 0.0, 0.7, 'highpass=f=200,asetrate=26000,aresample=22050', -8 ),
	( 'firework_whistle', 'Fireworks.ogg', 2.25, 0.95, 'highpass=f=900', -4 ),
	# the bursts in the air
	( 'firework_burst1', 'bang/fw_01.ogg', 0.0, None, '', -1 ),
	( 'firework_burst2', 'bang/fw_02.ogg', 0.0, None, '', -1 ),
	( 'firework_burst3', 'bang/fw_03.ogg', 0.0, None, '', -1 ),
	( 'firework_burst4', 'bang/fw_05.ogg', 0.0, None, '', -1 ),
	( 'firework_burst5', 'bang/fw_06.ogg', 0.0, None, '', -1 ),
	( 'firework_burst6', 'bang/fw_04.ogg', 0.0, None, '', -1 ),
	# the stars that crackle after a burst
	( 'firework_crackle1', 'Fireworks.ogg', 3.15, 0.85, 'highpass=f=1500', -4 ),
	( 'firework_crackle2', 'Fireworks.ogg', 65.3, 0.9, 'highpass=f=1500', -4 ),
	# the confetti cannon: a small sharp pop, bright
	( 'confetti_pop', 'bang/bang_02.ogg', 0.0, 0.45, 'highpass=f=900,asetrate=30000,aresample=22050', -6 ),
	( 'balloon_pop', 'balloon_pop_0.ogg', 0.0, None, '', -3 ),
	# the sparkler: the crackle of a fire made high and quick, a loop
	( 'sparkler_loop', 'fire-1.wav', 0.0, None, 'highpass=f=2500,asetrate=60000,aresample=22050,volume=2', -9 ),
	( 'flashlight_click', 'ui/switch2.wav', 0.0, None, '', -10 ),
	# a glow stick bent until the vial in it cracks: a short dry crack, the wood taken out of it
	( 'glowstick_snap', 'woodmetal/wood_cracking_03.ogg', 0.0, None, 'highpass=f=600,lowpass=f=7000', -6 ),
	# a match struck that catches (the recording was sped up for a flare, a little slower again)
	( 'match_strike', 'ignition.flac', 0.0, None, 'asetrate=37485,aresample=44100,highpass=f=150', -6 ),
	# a lantern set down on the ground: a light metal knock, its ring dulled
	( 'lantern_place', 'bfh/bfh1_metal_hit_02.ogg', 0.0, None, 'lowpass=f=4000', -10 ),
	# a sky lantern let go: its flame flares up with a soft whoosh
	( 'skylantern_rise', FIRESTAFF % 3, 0.0, 1.6, 'highpass=f=150,lowpass=f=6000,afade=t=in:d=0.15', -8 ),
)

# the loops that are made seamless: the sound, its source, where it starts, how long it is and how long its end is
# blended into its start (seconds), the filter and the peak in dB
LOOPS = (
	# the campfire: a fireplace, its rumble kept and its crackle a little dulled, low and warm
	( 'campfire_loop', 'fire.wav', 2.0, 10.0, 1.5, 'highpass=f=45,lowpass=f=6000', -8 ),
)


def fetch( folder ):
	for name, url in SOURCES.items():
		path = os.path.join( folder, name )
		if not os.path.exists( path ):
			subprocess.run( [ 'curl', '-sSL', '-A', 'Mozilla/5.0', '-o', path, url ], check=True )
	for name, sub in UNZIP.items():
		subprocess.run( [ 'unzip', '-o', '-q', os.path.join( folder, name ), '-d', os.path.join( folder, sub ) ], check=True )


def peak_db( path ):
	out = subprocess.run( [ 'ffmpeg', '-hide_banner', '-i', path, '-af', 'volumedetect', '-f', 'null', '-' ], capture_output=True, text=True ).stderr
	for line in out.splitlines():
		if 'max_volume' in line:
			return float( line.split( 'max_volume:' )[1].split( 'dB' )[0] )
	return 0.0


def cut( folder, name, source, start, length, filters, loud ):
	src = os.path.join( folder, source )
	tmp = os.path.join( folder, name + '.tmp.wav' )
	args = [ 'ffmpeg', '-v', 'error', '-y', '-ss', str( start ) ]
	if length:
		args += [ '-t', str( length ) ]
	chain = ','.join( f for f in ( filters, 'aformat=channel_layouts=mono', 'aresample=22050' ) if f )
	subprocess.run( args + [ '-i', src, '-af', chain, tmp ], check=True )
	dur = duration( tmp )
	# (a loop only the softest of fades, it plays on into its own start)
	fade = 0.004 if name.endswith( '_loop' ) else min( 0.08, dur * 0.25 )
	finish( tmp, name, 'afade=t=in:d=0.004,afade=t=out:st=%f:d=%f' % ( dur - fade, fade ), loud )


def duration( path ):
	return float( subprocess.run( [ 'ffprobe', '-v', 'error', '-show_entries', 'format=duration', '-of', 'csv=p=0', path ],
		capture_output=True, text=True ).stdout )


def finish( tmp, name, filters, loud ):
	"""Writes tmp as the sound name, through filters and as loud as asked (dB of its peak), and removes tmp"""
	gain = loud - peak_db( tmp )
	end = os.path.join( OUT, name + '.wav' )
	chain = ','.join( f for f in ( filters, 'volume=%fdB' % gain ) if f )
	subprocess.run( [ 'ffmpeg', '-v', 'error', '-y', '-i', tmp, '-af', chain,
		'-ac', '1', '-ar', '22050', '-c:a', 'pcm_s16le', end ], check=True )
	os.remove( tmp )
	print( '%-22s %.2f s' % ( os.path.relpath( end ), duration( end ) ) )


def loop( folder, name, source, start, length, blend, filters, loud ):
	"""A loop without a seam: its last blend seconds fade over into the blend seconds of the recording before its start,
	so its end runs on into its first sample"""
	src = os.path.join( folder, source )
	tmp = os.path.join( folder, name + '.tmp.wav' )
	pre = ','.join( f for f in ( filters, 'aformat=channel_layouts=mono', 'aresample=22050' ) if f )
	graph = ( '[0:a]%s,asplit[a][b];' % pre +
		'[a]atrim=start=%f:end=%f,asetpts=PTS-STARTPTS[body];' % ( blend, length + blend ) +
		'[b]atrim=start=0:end=%f,asetpts=PTS-STARTPTS[head];' % blend +
		'[body][head]acrossfade=d=%f:c1=qsin:c2=qsin' % blend )
	subprocess.run( [ 'ffmpeg', '-v', 'error', '-y', '-ss', str( start ), '-t', str( length + blend + 1.0 ), '-i', src,
		'-filter_complex', graph, tmp ], check=True )
	finish( tmp, name, '', loud )


def main():
	if len( sys.argv ) != 2:
		print( __doc__ )
		sys.exit( 1 )
	folder = os.path.abspath( sys.argv[1] )
	os.makedirs( folder, exist_ok=True )
	os.makedirs( OUT, exist_ok=True )
	fetch( folder )
	for c in CUTS:
		cut( folder, *c )
	for c in LOOPS:
		loop( folder, *c )


if __name__ == '__main__':
	main()
