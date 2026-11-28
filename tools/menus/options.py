"""The options screens of the new look: Setup and Controls, outside a game and in one (tools/menus/build.py).

One layout for the four of them: the pages of the screen as a row of tabs at its top, the settings of the open
page as a list of rows (its name at the left, its widget at the right) that the wheel moves, beside the list
what the row under the mouse is for, and a bar at the bottom with the way back. The code that draws and moves
all of that is in codemp/ui/ui_shared.c ("page", "tab", "scroll", "row", ITEM_TYPE_DESC, ITEM_TYPE_PAGESCROLL).

The rows of the old menu are taken as they are (their cvar, their list, their script) and put into the pages
by the tables below. A row the old menus did not have is written there in full."""
import menufile as mf
from menufile import Entry
from theme import *         # noqa: F401,F403
import texts
import canvas
from texts import ref

ROW_H = 22                  # a row of a list, and a heading in it
HEAD_SIZE = 16              # the heading of a card on a canvas, in its pixels (14 was hard to read in the level)
ROWS = 16                   # rows the window of a list shows
RAIL_ROWS = 17              #	and with the pages at the left
ROW_SCALE = 0.7
PAGE_SEARCH = 23            # the page of an item that shows while a search is on (PAGE_SEARCH of codemp/ui/ui_shared.h)
CLICK = ['play', '"sound/interface/button1.wav"', ';']
WINDOW = ['0.031', '0.055', '0.11', '0.97']
BAND = ['0.02', '0.04', '0.08', '0.50']         # the row of tabs and the bar at the bottom, as pages.FOOT


class Layout:
    """Where the parts of the screen are, in the units of its menu. rail: the pages are a list at the left (Setup and
    Controls), not a row of tabs at the top (the pages of the player, profile.py)."""

    def __init__(self, ingame, rail=False):
        self.ingame = ingame
        self.rail = None
        if ingame:
            # a window under the bar of the menu of a game
            self.menu = (16, 30, 608, 436)
            self.width = 608
            self.strip_y, self.left = 0, 12
            self.list = (12, 38, 380, ROWS * ROW_H)
            self.pane = (408, 38, 188, ROWS * ROW_H)
            self.bar_y, self.bar_h = 404, 32
        else:
            self.menu = (0, 0, 640, 480)
            self.width = 640
            self.strip_y, self.left = 34, 32
            self.list = (32, 72, 384, ROWS * ROW_H)
            self.pane = (432, 72, 176, ROWS * ROW_H)
            self.bar_y, self.bar_h = 446, 34
        self.right = self.width - self.left
        if rail:
            # (the redesign of 2026-11-01: the search and the pages at the left, the list in the middle, what the row
            # under the mouse is for at the right)
            top = 8 if ingame else 46
            bottom = self.bar_y - (8 if ingame else 6)
            x0 = 8 if ingame else 10
            self.rail = (x0, top, 122, bottom - top)
            self.search = (x0 + 6, top + 6, 110, 20)
            self.tab_x, self.tab_y, self.tab_w, self.tab_h = x0 + 6, top + 34, 110, 22
            lx = x0 + 136
            self.list = (lx, top + 4, 296 if not ingame else 278, RAIL_ROWS * ROW_H)
            px = self.list[0] + self.list[2] + 14
            self.pane = (px, top, self.width - px - x0, bottom - top)


# ---- the pages. An entry of a page:
#   ('head', text)                              a heading
#   ('old', group[, only][, skip])              the rows of that group of the old menu, in their order. only: just
#                                               these, in this order. skip: not these. Both by cvar or name.
#   ('yesno', name, cvar, what for)             a row the old menus did not have
#   ('slider', name, cvar, default, least, most, what for)
#   ('multi', name, cvar, ((name, value), ...), what for)
#   ('multistr', name, cvar, ((name, text), ...), what for)  the same for a cvar that holds a text
#   ('edit' | 'secret', name, cvar, letters, what for)
#   ('bind', name, command, what for)
#   ('bit', name, cvar, bit, what for)           on while that bit of the cvar is clear (the JA+ cp_pluginDisable)
#   ('open', name, page, what for)                a button that opens a page of its own (PAGES below), not a tab
#   ('menu', name, menu, what for)                a button that opens a window of its own (a menu of the lists)
#   ('exec', name, command, what for)             a button that runs a command of the game and closes the menus (in a level)
#   ('pick', name, cvar, what for)                a button that shows a model the cvar holds and opens the model picker
#                                               (modelpick.menu), which writes the model it is given into that cvar
SETUP = [
    ('@MENUS_VIDEO', '@MENUS_CONFIGURE_VIDEO_SETTINGS', [
        ('head', 'Quality'),
        ('multi', 'Quality', 'v_quality', (('Low', 0), ('Medium', 1), ('High', 2), ('Ultra', 3), ('Custom', 4)),
         'Sets anti-aliasing, shadows, materials, reflections and bloom at once. Low is the quietest for the graphics card. Custom: what you set yourself.'),
        ('head', 'Screen'),
        ('old', 'video', ('ui_r_resolution', 'ui_r_displaymode', 'ui_r_ext_multisample')),
        ('yesno', 'SMAA', 'v_smaa',
         'Smooths the jagged edges of the level after it is drawn. Far cheaper than anti-aliasing and works with it: anti-aliasing 2x with this looks close to 8x.'),
        ('old', 'video', ('r_swapinterval',)),
        ('multi', 'Frame Limit', 'com_maxfps', (('60', 60), ('90', 90), ('125', 125), ('144', 144), ('165', 165), ('240', 240),
                                                ('None', 0)), 'The most frames a second the game draws.'),
        ('old', 'video2', ('r_gamma',)),
        ('head', 'Detail'),
        ('old', 'video2', ('r_ext_texture_filter_anisotropic',)),
        ('yesno', 'Dynamic Glow', 'r_DynamicGlow', 'Lightsabers and lights glow.'),
        ('yesno', 'Texture Swaps of the Server', 'v_remaps', 'A server can swap a texture of the level for another one, or hide something that way. Off: none of that, you see the level as it is.'),
        ('exec', 'List of Texture Swaps ...', 'v_remaps_window', 'In a level: every texture the server swaps, each with its own switch.'),
        ('old', 'video2', ('advancedvideo',)),
    ]),
    ('Lighting', 'Shadows, materials, reflections, HDR and bloom.', [
        ('head', 'Shadows and Materials'),
        ('multi', 'Shadows', 'cg_shadows', (('Off', 0), ('Blob', 1), ('Real', 2)),
         'Real: the players cast shadows from the light of the level and from sabers and shots (traced rays where the graphics card has them, else shadow maps). Blob: a dark spot under them.'),
        ('yesno', 'Ray Tracing', 'v_rayTracing',
         'Shadows of the players traced by rays where the graphics card can do it. Off: shadow maps, which cost less. Needs a restart of the video.'),
        ('yesno', 'Materials', 'v_pbr',
         'Surfaces with a material are lit with their bumps, roughness and metal: they shine, and smooth ones mirror the room.'),
        ('slider', 'Moving Lights', 'v_dlightScale', 1.0, 0, 3,
         'How bright sabers, shots and explosions light the walls and the floor. 1 as meant.'),
        ('yesno', 'Reflections', 'v_ssr',
         'Smooth surfaces with a material mirror what is on the screen, on top of the reflections of the room.'),
        ('slider', 'Glowing Panels', 'v_panelGlow', 2.0, 0, 4,
         'How brightly the lamp panels of a level glow as light sources. With HDR they glow out past white. 0: as their texture.'),
        ('yesno', 'Panel Light on Players', 'v_panelLight',
         'Players near lamp panels are lit from them, the side that faces a panel brighter, from the panels their shadow falls away from. Needs real shadows.'),
        ('yesno', 'Tessellation', 'v_tessellation',
         'Materials with a height in their bump map get real bumps: the graphics card cuts their surfaces finer and lifts them. Off: they look carved by parallax instead, which costs less. Needs a graphics card with tessellation.'),
        ('yesno', 'Parallax', 'v_parallax',
         'Surfaces with a material and a height in their bump map look carved. Off: flat, faster.'),
        ('yesno', 'Automatic Materials', 'v_autoMaterials',
         'Levels without materials get them made from their textures, so every level shows them. Needs a restart of the video.'),
        ('head', 'HDR'),
        ('yesno', 'HDR', 'v_hdr',
         'Light brighter than white is kept: sabers, glows and lamps glow out instead of clipping. Needs a restart of the video. Costs a little speed.'),
        ('multi', 'Tone Mapping', 'v_tonemap', (('Off', 0), ('Original Look', 1), ('Filmic', 2)),
         'How bright light is put on the screen. Original Look: as the game was, bright light glows out softly. Filmic: as modern games, richer highlights and more contrast.'),
        ('slider', 'Exposure', 'v_exposure', 1.0, 0.5, 2, 'How bright the level is before it is tone mapped. 1 as it is.'),
        ('head', 'Bloom'),
        ('yesno', 'Bloom', 'tay_bloom', 'Bright parts of the level shine over their surroundings.'),
        ('slider', 'Bloom Strength', 'tay_bloomIntensity', 0.6, 0, 2, 'How strongly the bright parts shine.'),
        ('slider', 'Bloom Threshold', 'tay_bloomThreshold', 0.5, 0, 0.95, 'How bright a part has to be to shine.'),
    ]),
    ('Effects', 'Screen effects, saber slicing and blood.', [
        ('head', 'Screen Effects'),
        ('yesno', 'Screen Effects', 'v_screenFx', 'Master switch for all screen effects.'),
        ('yesno', 'Explosion Waves', 'v_fxBlast', 'Explosions send a wave through the air that bends the picture. Close by, the colours split.'),
        ('yesno', 'Ringing Ears', 'v_soundTinnitus', 'After an explosion close by the sound turns dull and your ears ring for a moment.'),
        ('yesno', 'Heat Haze', 'v_fxHeat', 'The air shimmers over jetpack flames, the flamethrower and the barrel of your own repeater or blaster after a long burst, which also smokes.'),
        ('yesno', 'Hit Feedback', 'v_fxHit', 'A red edge shows on the side a hit comes from, and the colours split for a moment. Below 30 health the colours drain and a heartbeat plays.'),
        ('yesno', 'Under Water', 'v_fxWater', 'Under water the picture sways, fades into the colour of the water and light plays on the floor. The sound is muffled. Drops run down the view after you surface.'),
        ('yesno', 'Force Looks', 'v_fxForce', 'Looks for the Force powers. Rage: dark red tunnel, veins and a quiet hum. Protect: a dome of energy. Absorb: blue streams drawn in. Speed: blur towards the middle. Push and pull: a wave through the air. Force Sight: a spirit world with mist, players as smoking ghosts and a dreamlike sound. Lightning: forked bolts that light the room, jump to metal, crawl on it and burn lines into floors and walls. Drain: streams of life flow from the drained into the hand. Heal, Protect, Absorb and Rage light the room in their colour, a grip darkens the edges and dulls the sound for who is held, Speed muffles it.'),
        ('yesno', 'Saber Clash and Heat', 'v_fxSaber', 'Clashing blades flash. The air around a lit blade is hot.'),
        ('head', 'Slicing'),
        ('multi', 'Slice Bodies', 'v_slice', (('Off', 0), ('On, Lying Bodies Often', 1), ('On, Lying Bodies Once', 2), ('On, Not Lying Bodies', 3)),
         'A saber kill cuts the body through along the swing, with a burnt, glowing cut. A body that lies on the ground can be cut again by a swing through it: several times, once, or not at all. Needs the Vulkan renderer.'),
        ('multi', 'Blood', 'v_gore', (('Off', 0), ('Screen and Ground', 1), ('Ground Only', 2)),
         'Blood of a body that was cut. Ground Only: pools and streaks, no spray and no blood on your view. Off: the cut stays.'),
        ('multi', 'Remove Cut Parts', 'v_sliceTime', (('As Long as the Body', 0), ('After 15 s', 15), ('After 30 s', 30), ('After 60 s', 60)),
         'When the parts of a cut body and their blood fade. Sooner helps on busy servers.'),
        ('head', 'Particles'),
        ('yesno', 'Soft Particles', 'v_softParticles', 'Smoke, dust and fire fade out where they meet walls and the floor, instead of cutting into them with a hard edge. Vulkan only.'),
        ('yesno', 'GPU Sparks', 'v_gpuSparks', 'Saber hits, clashes, shots and explosions throw sparks the graphics card simulates: hundreds at once, glowing, cooling and bouncing off walls and floors. Vulkan only.'),
        ('slider', 'Spark Embers', 'v_gpuSparksEmbers', 1.0, 0, 3,
         'How long sparks that land on the floor lie there glowing as embers before they go out. 1 as meant, 0 not at all. Vulkan only.'),
        ('yesno', 'Lit Particles', 'v_litParticles', 'Smoke, dust and steam take the light of the place they are in: dark in a dark corridor, bright next to a saber. Fire and sparks glow as they are. Vulkan only.'),
        ('head', 'Saber Scars'),
        ('yesno', 'Saber Scars', 'v_saberScars', 'A blade melts a glowing cut into walls and floors. It cools from white to red and leaves a charred groove. Off: the marks of the game.'),
        ('multi', 'Scars Stay', 'v_saberScarTime', (('After 10 s', 10), ('After 30 s', 30), ('After 60 s', 60), ('After 2 min', 120)),
         'How long the charred cuts stay before they fade.'),
        ('yesno', 'Smoke and Embers', 'v_saberScarFx', 'Smoke rises, embers fall and the air shimmers over a fresh cut.'),
    ]),
    ('@MENUS_SOUND', '@MENUS_CONFIGURE_SOUND_SETTINGS', [
        ('head', 'Volume'),
        ('old', 'sound', ('s_volume', 's_musicvolume', 's_volumevoice')),
        ('yesno', 'Sound in the Background', 'v_soundUnfocused',
         'The game goes on playing its sound while it is not in front or is minimized.'),
        ('head', '3D Sound'),
        ('old', 'sound', ('v_spatialquality', 'v_spatialhrtf', 'v_spatialreverb')),
        ('yesno', 'Room Reflections', 'v_spatialReflections', 'The room around you rings.'),
        ('multi', 'Echo', 'v_spatialEcho', (('Real Time', 0), ('Precalculated', 1)),
         'Real time: worked out as you go, the loudest sounds echo on their own. Precalculated: worked out once per level and kept, steady while you move, all sounds ring with the room you are in.'),
        ('multi', 'Echo Calculation', 'v_spatialGpu', (('Graphics Card', 1), ('CPU', 0)),
         'Graphics Card: the rays of the echo are traced on the graphics card, which leaves the CPU free. CPU: they are traced on the CPU. Where the card cannot do it, the CPU is used. Does nothing with a precalculated echo.'),
        ('multi', 'Echoes of Their Own', 'v_spatialSources', (('Off', 0), ('4', 4), ('8', 8), ('12', 12), ('16', 16)),
         'How many of the loudest sounds echo off the walls around them. More costs more time a frame.'),
        ('yesno', 'Sound Around Corners', 'v_spatialPaths', 'A sound finds its way around corners.'),
        ('yesno', 'Physically Based Sound', 'v_spatialPhysical',
         'Sounds fade with the distance as real ones do and carry further. Far away they always lose their highs and arrive at the speed of sound.'),
        ('yesno', 'Doppler Effect', 's_doppler', 'What comes closer or goes away changes its pitch.'),
        ('head', 'Sabers'),
        ('yesno', 'Saber Sounds', 'v_saberSounds',
         'The hum of a blade follows how fast it moves, each stance has swings of its own, and a blade that passes close to your head is heard.'),
        ('head', 'Hits'),
        ('yesno', 'Hit Sounds', 'tay_hitSounds', 'A short tick when your shots or your blade hit someone.'),
        ('yesno', 'Kill Sound', 'tay_killSound', 'Two notes when you kill someone.'),
        ('head', 'Voice Chat'),
        ('old', 'voicechat'),
        ('head', 'Boombox'),
        ('yesno', 'Boomboxes', 'v_boomboxes', 'See and hear the boomboxes on a VisionJK server, which play songs of YouTube.'),
        ('slider', 'Boombox Volume', 'v_boomboxVolume', 0.6, 0, 1, 'How loud the songs of the boomboxes are for you.'),
    ]),
    ('Game', 'The game, lightsabers, duels and what players and weapons look like.', [
        ('head', 'Game'),
        ('old', 'options', None, ('cl_allowdownload', 'se_language', 's_language', 'langapply', 'v_updatechannel', 'visionlookbutton')),
        ('head', 'Language'),
        ('old', 'options', ('se_language', 's_language', 'langapply')),
        ('head', 'Lightsabers'),
        ('multi', 'Blade Look', 'v_saberStyle', (('Classic', 0), ('SFX', 1)),
         'SFX: a thin white core in a glow that is smeared over the swing. RGB styles and black stay classic.'),
        ('yesno', '3D Blades', 'v_saber3D', 'Blades as 3D light with the Vulkan renderer, ending at walls and glowing over the swing. Off: the flat blade of the look above.'),
        ('slider', 'Trail Length', 'v_saberTrailLength', 1, 0, 4, 'How long the trail behind a swinging blade is.'),
        ('slider', 'Blade Core', 'v_saberCoreScale', 1, 0.25, 3, 'How thick the white core of a blade is.'),
        ('slider', 'Blade Glow', 'v_saberGlowScale', 1, 0.25, 3, 'How wide the glow around a blade is.'),
        ('yesno', 'Ignition', 'v_saberIgnition', 'The blade flickers as it comes out and goes in and when it deflects a shot, its light grows with it, and hilts differ between the ignition sounds of the game.'),
        ('yesno', 'Hilts', 'v_saberHilts', 'A saber that is switched off hangs on the belt and swings with the walk (not the staff). When a player dies the hilt falls to the floor and rolls.'),
        ('yesno', 'Saber Team Colours', 'tay_saberTeamColors', 'In team games every blade in the colour of its team. Off: blades keep their colour.'),
        ('yesno', 'Two-Coloured Staff', 'tay_saberStaffColors', 'The second blade of a staff in the second saber colour.'),
        ('head', 'Duels'),
        ('multi', 'Others in a Duel', 'v_duelEffect',
         (('Game', 0), ('Tinted', 1), ('Shield', 2), ('Damaged Shield', 3), ('Force Shell', 4), ('Sight Shell', 5),
          ('Half Shield', 6), ('Cloaked', 7), ('Sight Bubble', 8)),
         'How players look who are in a duel you are not part of. Their colour is v_duelColour in the console.'),
        ('yesno', 'Their Blades', 'v_duelShowSabers', 'The blades of players who are in a duel you are not part of.'),
        ('head', 'Players'),
        ('pick', 'Enemy Model', 'tay_forceEnemyModel', 'Every opponent is shown in the model you pick. As They Chose: each keeps his own.'),
        ('pick', 'Ally Model', 'tay_forceAllyModel', 'Every team mate is shown in the model you pick. As They Chose: each keeps his own.'),
        ('head', 'Weapons'),
        ('yesno', 'Weapon Effects', 'v_weaponImpacts', 'Shots throw sparks, splinters or dust and sound by what they hit, bolts glow and leave a short trail, and a bolt that bounces off metal whines away. Explosions throw debris, shake dust from the ceiling and leave small fires. Thermal detonators, mines and charges blink and beep, DEMP2 arcs crawl over walls, flechette shards stay in them, charged shots and the concussion beam push rings of air, and the rope of the hook sags. A bolt that passes close to your head is heard, a rocket howls past, and your shots sound higher as the ammunition runs out. Sparks need GPU Sparks.'),
        ('yesno', 'Jedi Outcast Shots', 'tay_jk2Effects', 'Shots drawn as crisply as in Jedi Outcast. Counts from the next level.'),
        ('multi', 'Disruptor Beam', 'tay_disruptorBeam', (('Game', 0), ('Line', 1), ('Spiral', 2)), 'How the shot of the disruptor looks.'),
        ('multistr', 'Disruptor Colour', 'tay_disruptorColor',
         (('Cyan', ''), ('White', '1 1 1'), ('Red', '1 0.2 0.2'), ('Green', '0.2 1 0.3'), ('Yellow', '1 0.9 0.2'), ('Purple', '0.7 0.3 1')),
         'The colour of the disruptor shot. In team games the colour of the team.'),
        ('yesno', 'Scope Lens', 'v_scope', 'The zoomed disruptor shows the level through a lens. Off: the flat black mask.'),
        ('yesno', 'Zoom with Mouse Wheel', 'v_scopeWheelZoom', 'While the disruptor zoom is locked, the mouse wheel zooms in and out.'),
        ('slider', 'Motion Tracker Speed', 'v_motionThreshold', 40, 10, 200, 'The speed a player needs before the tracker of the disruptor scope picks him up.'),
        ('yesno', 'Binocular Lens', 'v_binoculars', 'The binoculars look through a lens with mouse wheel zoom, the distance and a compass.'),
        ('yesno', 'Rocket Lock-On', 'v_lockOn', 'The lock of the rocket launcher draws brackets that close in on the target and beeps higher with every step.'),
    ]),
    ('HUD', 'What the screen shows around the level, the view and the crosshair.', [
        ('head', 'HUD'),
        ('yesno', 'New HUD', 'v_hud', 'The HUD of VisionJK. Off: the HUD of the game.'),
        ('slider', 'Feed Lines', 'v_hudFeedLines', 6, 1, 16, 'How many lines the feed at the upper left shows at most. Needs the new HUD.'),
        ('yesno', 'Match Card', 'v_hudMatchCard', 'The card at the upper right with the game type, the clock, your place and the leader. Needs the new HUD.'),
        ('slider', 'Blur Behind Panels', 'v_backdropBlur', 1, 0, 3,
         'Frosted glass: what is behind the HUD panels, the chat box and the console is blurred. 0: off. Needs the Vulkan renderer.'),
        ('head', 'View'),
        ('slider', 'Field of View', 'cg_fov', 80, 60, 130, 'How wide you see.'),
        ('slider', 'Camera Distance', 'cg_thirdPersonRange', 80, 40, 200, 'How far the camera is behind you in third person.'),
        ('yesno', 'Smooth Camera', 'cg_smoothCamera', 'The camera behind you follows the same at every frame rate. It trails a little further behind.'),
        ('head', 'Crosshair'),
        ('slider', 'Crosshair Size', 'cg_crosshairSize', 24, 12, 64, 'The size of the crosshair.'),
        ('multistr', 'Crosshair Colour', 'tay_crosshairColor',
         (('White', ''), ('Green', '0.2 1 0.3 1'), ('Cyan', '0.2 0.9 1 1'), ('Yellow', '1 0.9 0.2 1'), ('Orange', '1 0.5 0 1'),
          ('Red', '1 0.2 0.2 1'), ('Pink', '1 0.4 0.9 1')),
         'The colour of the crosshair with nothing under it.'),
        ('slider', 'Name Opacity', 'tay_crosshairNamesOpacity', 0.5, 0, 1, 'How clearly the name of the player under the crosshair shows.'),
        ('multi', 'Lead Indicator', 'tay_leadIndicator', (('Off', 0), ('On', 1), ('With Own Ping', 2)),
         'Where to aim so a shot that flies meets a moving opponent. Many servers count this as an aim aid.'),
        ('head', 'On Screen'),
        ('yesno', 'Show Frame Rate', 'cg_drawFPS', 'Frames a second, the ping and its course in the corner of the screen.'),
        ('yesno', 'Show Timer', 'cg_drawTimer', 'The time of the level in the corner of the screen.'),
        ('yesno', 'Timer Milliseconds', 'tay_timerMsec', 'The timer of the level with milliseconds.'),
        ('yesno', 'Timer Counts Down', 'tay_timerCountdown', 'The timer shows what is left of the time limit, if there is one.'),
        ('head', 'Team'),
        ('slider', 'Team Overlay Size', 'tay_teamOverlayScale', 1, 0.5, 2.5, 'How large the list of your team mates is.'),
        ('yesno', 'Team Overlay Weapons', 'tay_teamOverlayWeapons', 'The weapon each team mate holds, after the numbers.'),
        ('yesno', 'Team Overlay Bars', 'tay_teamOverlayBar', 'Health and armour of team mates as a thin bar under the numbers.'),
        ('yesno', 'Spectator Map', 'tay_specHud', 'While you watch, a map of the players around: with the new HUD in the corner at the bottom right, in the look of its radar.'),
        ('slider', 'Spectator Map Size', 'tay_specHudScale', 1, 0.5, 2, 'How large the map of the players is while you watch (the HUD of the game; the new HUD has it at one size).'),
        ('head', 'Console'),
        ('slider', 'Console Text Size', 'con_scale', 1, 0.5, 3, 'The size of the text of the console.'),
        ('slider', 'Console Opacity', 'con_opacity', 1, 0.2, 1, 'How much of the game shows through the console.'),
        ('multi', 'Console Clock', 'tay_consoleClock', (('Off', 0), ('Time', 1), ('Date and Time', 2)), 'A clock in the corner of the console.'),
    ]),
    ('Chat & Social', 'The chat box, alerts, what stands above the heads, your music and clicking players.', [
        ('head', 'Chat Box'),
        ('yesno', 'Own Chat Line', 'v_chatInput', 'Type into the chat box of VisionJK, with history and links.'),
        ('yesno', 'Chat Emoji', 'tay_chatEmoji', 'Codes like :smile: are drawn as pictures in the chat box.'),
        ('yesno', 'Chat Log', 'tay_chatLog', 'Every chat line is written into the folder chatlogs, with the time.'),
        ('head', 'Alerts'),
        ('yesno', 'Chat Beep', 'cg_chatBeep', 'A sound when somebody says something.'),
        ('multi', 'Name Alert', 'tay_notify', (('Off', 0), ('Marked', 1), ('Marked and Sound', 2)),
         'A chat line with your name or one of the words below is marked gold.'),
        ('edit', 'Name Alert Words', 'tay_notifyWords', 64, 'More words that mark a chat line gold, besides your name. Separated by blanks or commas.'),
        ('multi', 'Notifications', 'v_notify', (('Off', 0), ('Shown', 1), ('Shown and Sound', 2)),
         'Tells, your name in the chat, boombox lines and new versions show in the feed at the upper left.'),
        ('head', 'Above the Heads'),
        ('yesno', 'Chat Bubbles', 'v_chatBubbles', 'What a player says stands above his head.'),
        ('slider', 'Bubble Range', 'v_bubbleRange', 1200, 300, 3000, 'How far away a bubble is still drawn.'),
        ('yesno', 'Player Statuses', 'v_playerStatuses', 'Away from keyboard and music above the heads of the others.'),
        ('multi', 'Name Tags', 'v_nameTags', (('Off', 0), ('Near the Crosshair', 1), ('Always', 2)),
         'Names above the heads of the players you can see: of who is near your crosshair and of your team mates, or of everyone. The one under the crosshair gets a larger tag with his health.'),
        ('head', 'Hats and Capes'),
        ('multistr', 'Hat', 'tay_hat',
         (('None', ''), ('Afro', 'afro'), ('Beard', 'beard'), ('Bucket', 'bucket'), ('Cap', 'cap'), ('Propeller Cap', 'cringe'),
          ('Crown', 'crown'), ('Fedora', 'fedora'), ('Fedora 2', 'fedora2'), ('Fedora 3', 'fedora3'), ('Fedora 4', 'fedora4'),
          ('Glasses', 'glasses'), ('Graduation Cap', 'gradcap'), ('Headcrab', 'headcrab'), ('Horns', 'horns'),
          ('Mario Cap', 'mario'), ('Mask', 'mask'), ('Metal Helmet', 'metalhelm'), ('Plague Mask', 'plaguemask'),
          ('Predator Helmet', 'predatorhelm'), ('Pumpkin', 'pumpkin'), ('Santa Hat', 'santahat'), ('Sombrero', 'sombrero'),
          ('Super Saiyan Hair', 'supersaiyan'), ('Top Hat', 'tophat')),
         'What you wear on your head. Other players of VisionJK see it.'),
        ('multistr', 'Cape', 'tay_cape',
         (('None', ''), ('Royal Cape', 'royalcape'), ('Vader Cape', 'vadercape'), ('Yoda', 'yodacape'), ('Grogu', 'grogucape'),
          ('Goose', 'goose'), ('Crowbar', 'crowbar'), ('AK-47', 'ak47'), ('Rocket Launcher', 'rpg')),
         'What you wear on your back. Other players of VisionJK see it.'),
        ('multi', 'Show Them', 'tay_showCosmetics', (('Off', 0), ("Everybody's", 1), ('Mine on Everybody', 2)),
         'What players wear on their heads and backs. Only players of VisionJK wear them.'),
        ('yesno', 'Seasonal Hats', 'tay_seasonalCosmetics', 'A Santa hat at Christmas and a pumpkin at Halloween for those without a hat.'),
        ('head', 'My Music'),
        ('yesno', 'Show My Music', 'v_shareMusic', 'Tell the others what you listen to. Everybody on the server reads it.'),
        ('open', 'Choose Players of My Music ...', 'musicplayers',
         'Which players of music may be told: only the songs of the ones you tick are shown to the others.'),
        ('head', 'Clicking Players'),
        ('yesno', 'Select Players', 'v_selectPlayers',
         'With the mouse free, a click on a player opens a card with what you can do with him.'),
        ('yesno', 'Selection Outline', 'v_selectOutline', 'A glowing outline around the player under the mouse.'),
        ('yesno', 'Keep Scoreboard on Double Tap', 'v_scoresPick',
         'The scoreboard key pressed twice quickly keeps the board open, with the mouse free to click a player.'),
        ('head', 'Discord'),
        ('multi', 'Discord Profile', 'v_discord', (('Off', 0), ('Everything', 1), ('Minimal', 2)),
         'What your Discord profile shows while the Discord app runs. Everything: server, map, score, players and the song near you, and friends can join you. Minimal: only that you are in a game.'),
    ]),
    ('JA+', 'The features of the JA+ client plugin, clan and admin login.', [
        ('head', 'Looks'),
        ('bit', 'New Drain Effect', 'cp_pluginDisable', 0, 'Force drain shows the wide new effect. Off: the effect of the game.'),
        ('bit', 'New Force Effects', 'cp_pluginDisable', 5, 'The effects of the single player force animations and of the grabs.'),
        ('bit', 'New Force Sight', 'cp_pluginDisable', 7, 'The look of Force Sight of the plugin.'),
        ('bit', 'New Other Dimension Look', 'cp_pluginDisable', 8, 'The look of the other dimension of the plugin. Off: a plain overlay over the screen.'),
        ('bit', 'See Black Sabers', 'cp_pluginDisable', 3, 'Black blades are shown black. Off: they are shown red.'),
        ('bit', 'Sabers on the Body', 'cp_pluginDisable', 9, 'Sabers that are not drawn hang on the body.'),
        ('bit', 'New Death Messages', 'cp_pluginDisable', 6, 'Off: the messages of the game for deaths in water, lava and falls.'),
        ('head', 'Duels'),
        ('bit', 'Hide Players of Other Duels', 'cp_pluginDisable', 1, 'Players in a duel you are not part of fade out and your crosshair ignores them.'),
        ('bit', 'Camera Turn After a Duel', 'cp_pluginDisable', 2, 'When your private duel ends the camera turns around you.'),
        ('bit', 'Auto Replier', 'cp_pluginDisable', 4, 'Answers tells with the texts of the auto replier file while you are away.'),
        ('head', 'Movement'),
        ('bit', 'Ledge Grab', 'cp_pluginDisable', 10, 'Grab ledges you jump at and pull yourself up. Only on JA+ servers that allow it.'),
        ('bit', 'New DFA Primary', 'cp_pluginDisable', 11, 'Primary attack: the death from above of the plugin. Only on JA+ servers that allow it.'),
        ('bit', 'New DFA Secondary', 'cp_pluginDisable', 12, 'Secondary attack: the death from above of the plugin. Only on JA+ servers that allow it.'),
        ('bit', 'No Single Player Cartwheel', 'cp_pluginDisable', 13, 'The cartwheel without the single player move. Only on JA+ servers that allow it.'),
        ('head', 'Clan and Admin'),
        ('secret', 'Clan Password', 'cp_clanPwd', 32,
         'Clan chat and clan radio reach everybody on the server who has the same one. The server sees it.'),
        ('secret', 'Admin Password', 'cp_login', 32, 'Sent to a JA+ server when you join, to log you in as admin.'),
        ('slider', 'Other Dimension Players', 'cp_altDimAlpha', 40, 0, 255, 'How visible players of the other dimension are.'),
    ]),
    ('TaystJK', 'The movement tools of TaystJK: speedometer, strafe helper, trails and goals.', [
        ('head', 'Movement'),
        ('yesno', 'Speedometer', 'tay_speedometer', 'Your speed under the crosshair, and the speeds of your last jumps.'),
        ('slider', 'Speedometer Size', 'tay_speedometerSize', 1, 0.5, 2, 'How large the speedometer is.'),
        ('slider', 'Jumps Shown', 'tay_speedometerJumps', 5, 0, 16, 'How many of your last jumps the speedometer lists with their speed.'),
        ('yesno', 'Strafe Helper', 'tay_strafeHelper', 'A bar under the crosshair that shows where to turn to gain speed.'),
        ('yesno', 'Snap HUD', 'tay_snapHud', 'In the air, the angles where the rounding of the game gives a little more speed.'),
        ('yesno', 'Pitch HUD', 'tay_pitchHud', 'A mark where your view would be at a chosen pitch.'),
        ('slider', 'Pitch HUD Angle', 'tay_pitchHudAngle', 15, -90, 90, 'The pitch the mark of the pitch HUD stands at.'),
        ('multi', 'Strafe Trails', 'tay_strafeTrail', (('Off', 0), ('Mine', 1), ('Everybody', 2)),
         'A fading line on the ground along where players ran.'),
        ('slider', 'Strafe Trail Time', 'tay_strafeTrailLife', 3, 0.5, 30, 'How many seconds a strafe trail takes to fade.'),
        ('yesno', 'Movement Keys', 'tay_movementKeys', 'The keys you move with on the screen, lit while held.'),
        ('slider', 'Movement Keys Size', 'tay_movementKeysSize', 1, 0.5, 2, 'How large the movement keys on the screen are.'),
        ('head', 'Goals'),
        ('slider', 'Start Goal', 'tay_startGoal', 0, 0, 1500, 'The speedometer turns gold from this speed on. 0: off.'),
        ('slider', 'Jump Goal', 'tay_jumpGoal', 0, 0, 1500, 'Jumps at least this fast are gold in the list of jumps. 0: off.'),
    ]),
    ('Network', 'Downloads, the connection and security.', [
        ('head', 'Downloads'),
        ('old', 'options', ('cl_allowdownload',)),
        ('yesno', 'Choose Downloads', 'v_downloadReview',
         'Before a download choose the files of the server, and see what is in them before they are used.'),
        ('yesno', 'Keep Downloads', 'v_downloadKeep', 'Keep downloaded files in the folder downloads. Off: for this session only.'),
        ('yesno', 'Web Downloads', 'v_downloadHttp',
         'Files of a server that names a web address for them come from there, much faster. Off: from the server itself.'),
        ('head', 'Connection'),
        ('multi', 'Smooth Jittery Lines', 'v_netSmooth', (('Off', 0), ('Up to 20 ms', 20), ('Up to 40 ms', 40), ('Up to 80 ms', 80)),
         'On a line whose snapshots come unevenly the game is drawn a little later, so that nothing stutters.'),
        ('head', 'Security'),
        ('yesno', 'Intrusion Log', 'v_ids',
         'Write down what a server sends that no server of the game does, and leave one that keeps at it.'),
        ('yesno', 'Key Login by Agent', 'v_authAgent', 'The admin login asks your ssh-agent for the key (1Password, OpenSSH).'),
        ('edit', 'Key File', 'v_authKeyFile', 120, 'The file with the key for the admin login, where no agent has it.'),
    ]),
    ('VisionJK', 'Updates, the changelog, cleaning up and the menus.', [
        ('head', 'Updates'),
        ('yesno', 'Check for Updates', 'v_updateCheck', 'Ask at every start whether a newer version is out.'),
        ('multistr', 'Update Channel', 'v_updateChannel', (('Stable', 'stable'), ('Development', 'dev')),
         'Stable: the releases. Development: early test builds, and the releases when they are newer.'),
        ('menu', 'Changelog', 'changelog_popmenu', 'What changed in each version, and what a new version brings.'),
        ('head', 'Maintenance'),
        ('menu', 'Clean Up Settings', 'cvarclean_popmenu', 'Settings this version does not have, old names of settings, and settings no code used for a month.'),
        ('menu', 'Clear Caches', 'cacheclean_popmenu', 'Free disk space: textures, materials, sounds and sound paths the game keeps.'),
        ('head', 'Menus'),
        ('yesno', 'Classic Menus', 'v_classic', 'The menus of the game as they were. Counts from the next start of the game.'),
        ('yesno', '3D Menu', 'v_immersiveMenu', 'In a game an open menu stands in the level next to you.'),
        ('slider', 'Menu Blur', 'v_menuBlur', 1, 0, 4, 'How far the level behind an open menu is out of focus.'),
        ('slider', 'Menu Size', 'v_menu3dScale', 1, 0.5, 1.5, 'How big the menu is that stands in the level.'),
    ]),
    ('@MENUS_MODS', 'Game folders with other mods.', [('mods',)]),
]

CONTROLS = [
    ('@MENUS_MOVEMENT', 'The keys you move with.', [('old', 'movecontrols')]),
    ('@MENUS_INTERACTION', 'Attack, use and look.', [('old', 'attackcontrols')]),
    ('@MENUS_WEAPONS', 'The keys of the weapons.', [('old', 'weaponcontrols')]),
    ('Force Powers', 'The keys of the force powers.', [('old', 'forcecontrols'), ('old', 'forcecontrols2')]),
    ('@MENUS_MOUSE_JOYSTICK', 'Mouse and joystick.', [('old', 'joycontrols')]),
    ('@MENUS_OTHER', 'Chat, scores and gestures.', [('old', 'othercontrols')]),
    ('Extras', 'Keys for what VisionJK and JA+ add to the game.', [
        ('head', 'JA+'),
        ('old', 'japluscontrols', ('+button12', 'jetpack', 'engage_fullforceduel', 'ui_openmenu modsay')),
        ('head', 'VisionJK'),
        ('old', 'japluscontrols', ('+v_voice', '+v_voiceclan')),
        ('bind', 'Free the Mouse (Select Players)', '+v_cursor',
         'Hold to point at players with the mouse: a click opens what you can do with one.'),
        ('bind', 'Quick Wheel (Boombox)', '+v_radial',
         'Hold for a wheel: put a boombox or a sound system down, or work the one you look at. Let go on a choice.'),
        ('bind', 'Scoreboard with Mouse', 'v_scores_pick',
         'Opens the scoreboard with the mouse free: a click on a row opens what you can do with that player.'),
        ('bind', 'Command Menu', 'v_commandmenu',
         'Opens lists of what VisionJK can do, from the boombox to emotes and votes: a number key or a click picks one.'),
        ('bind', 'Tool Window (Sandbox)', 'v_tools',
         'Opens the toolgun window (after amsandbox): pick a tool and set its colour, material or properties.'),
        ('bind', 'Model Store', 'v_modelbrowser',
         'Opens the model store of jka.vision: get player models others uploaded, and use them at once.'),
        ('bind', 'Throw Snowball', '+v_snowball',
         'Hold to wind up, let go to throw: the longer you hold, the further it flies. Only players of VisionJK see it.'),
        ('bind', 'Water Gun', '+v_water',
         'Hold to spray water where you look: it splashes, leaves puddles that dry, and who is hit sees drops run down the view. Only players of VisionJK see it.'),
        ('bind', 'Flashlight', 'v_flashlight',
         'Switches a flashlight on and off: a cone of light from your head where you look, with shadows. Vulkan only. Only players of VisionJK see it.'),
        ('bind', 'Firework', 'v_firework',
         'Launches a rocket in front of you that bursts high up in one of six kinds and eight colours and lights the level. Only players of VisionJK see it.'),
        ('bind', 'Confetti Cannon', 'v_confetti',
         'Pops a cloud of coloured confetti where you look, which flutters down. Only players of VisionJK see it.'),
        ('bind', 'Balloon', 'v_balloon',
         'Lets go of a balloon in one of eight colours: it rises on its string, stays under a ceiling and pops after a while. Only players of VisionJK see it.'),
        ('bind', 'Sparkler', 'v_sparkler',
         'Lights a sparkler in your left hand and puts it out again; it burns down by itself after 40 seconds. Only players of VisionJK see it.'),
        ('bind', 'Instrument', 'v_instrument',
         'Takes out an instrument, the next one each time: piano, harp, bells, recorder, then none. While one is out the keys 1 to 0 play its notes instead of changing the weapon. Only players of VisionJK hear it.'),
        ('bind', 'Campfire', 'v_campfire',
         'Lights a campfire on the floor in front of you, with crackle, rising embers and flickering light; use it again to put it out. Only players of VisionJK see it.'),
        ('bind', 'Lantern', 'v_lantern',
         'Puts a camping lantern on the floor in front of you. Up to four lanterns and candles stand at once, the oldest goes; the command v_lantern clear takes them all away. Only players of VisionJK see it.'),
        ('bind', 'Candle', 'v_candle',
         'Puts a burning candle on the floor in front of you. It counts with the lanterns: four at once. Only players of VisionJK see it.'),
        ('bind', 'String of Lights', 'v_lights',
         'Hangs a string of coloured lights: look at one end and press, look at the other end and press again; a third press takes it down. Only players of VisionJK see it.'),
        ('bind', 'Sky Lantern', 'v_skylantern',
         'Lets go of a glowing paper lantern that rises slowly and drifts with the wind. Only players of VisionJK see it.'),
        ('bind', 'Glow Stick', 'v_glowstick',
         'Cracks a glow stick and throws it where you look: it bounces, rolls and glows in its colour for a minute and a half. Only players of VisionJK see it.'),
        ('bind', 'RC Car', 'v_rccar',
         'Puts a remote controlled droid in front of you and you drive it: W and S drive, A and D steer, Space hops, the mouse looks, Esc puts it away. Only players of VisionJK see it.'),
        ('bind', 'Spray', 'v_spray',
         'Puts your picture on the wall you look at. Choose it with v_sprayImage: an emoji of the chat such as heart, or your own png, jpg, tga or animated gif from the sprays folder. Only players of VisionJK see it.'),
        ('bind', 'Send Emoji', 'v_emote',
         'Sends the emoji of v_emoteImage to the player under your crosshair: it flies to their head and pops above it. It can be a chat emoji (such as laughing) or an interactive one made on jka.vision. Only players of VisionJK see it.'),
        ('bind', 'Table Tennis', 'v_pingpong',
         'Puts a table tennis table in front of you and you play from its near end: the mouse moves the paddle, a click serves, Esc leaves. A player who stands at the far end and uses it there plays against you. Only players of VisionJK see it.'),
        ('bind', 'Tennis', 'v_tennis',
         'Puts a tennis court on the floor in front of you and you play on your half: you run with the movement keys, the racket hits the ball by itself toward where you look, Use serves. A player who stands on the far half and uses it there plays against you. Only players of VisionJK see it.'),
        ('bind', 'Drawing Board', 'v_board',
         'Opens the drawing board: paint a small picture with the mouse (32 colours) or bring in a picture file, and hold it up in front of you or over your head, or put it away. Only players of VisionJK see it.'),
        ('bind', 'Photo Mode', 'v_photo',
         'The camera circles you for a picture: mouse turns, wheel moves, right button takes it, Esc leaves.'),
    ]),
]

SCREENS = {'setup.menu': SETUP, 'ingame_setup.menu': SETUP, 'controls.menu': CONTROLS, 'ingame_controls.menu': CONTROLS}

# The before and after of a setting, in the pane while its row has the focus ("descPic" of the row, codemp/ui/ui_shared.c).
# By the cvar of the row: the picture (gfx/menus/vision/setup/<picture>_a and _b), the names of the two values, and
# for tools/menus/pictures.py, which takes them in the game: what it sets for a and for b, whether that needs a restart
# of the video, the view (VIEWS of pictures.py) and the part of the frame that is kept (left, top, width as parts of
# it; the height is 9/16 of the width).
# Only settings whose difference shows at the size of the pane are here: anti-aliasing was taken and looked the same
# on both sides (2026-10-30). The name of a value is a
# reference to a text or a number without quotes: the reader of the menu files takes a string with % apart, and it
# joins strings in quotes that stand next to each other into one.
PICTURE_DIR = 'gfx/menus/vision/setup'
PICTURE_STAIRS = ('stairs', (0.0, 0.0, 0.7))          # the stairs and the wall above them, for glow and bloom
PICTURE_ROOM = ('stairs', (0.0, 0.0, 1.0))
PICTURES = {
    'r_gamma': ('brightness', '0.8', '1.4', (('r_gamma', 0.8, 1.4),), True, PICTURE_ROOM),
    'r_dynamicglow': ('glow', '@MENUS_OFF', '@MENUS_ON', (('r_DynamicGlow', 0, 1),), True, PICTURE_STAIRS),
    'tay_bloom': ('bloom', '@MENUS_OFF', '@MENUS_ON', (('tay_bloom', 0, 1),), False, PICTURE_STAIRS),
    'tay_bloomintensity': ('bloomstrength', '0.3', '1.2', (('tay_bloom', 1, 1), ('tay_bloomIntensity', 0.3, 1.2)), False,
                           PICTURE_STAIRS),
    'tay_bloomthreshold': ('bloomthreshold', '0.8', '0.3', (('tay_bloom', 1, 1), ('tay_bloomThreshold', 0.8, 0.3)), False,
                           PICTURE_STAIRS),
}

# what a row takes over from the item of the old menu: what it is and does, not how it looked
KEEP = ('name', 'group', 'type', 'text', 'cvar', 'cvarfloat', 'cvarfloatlist', 'cvarstrlist', 'feeder', 'action', 'desctext',
        'cvartest', 'showcvar', 'hidecvar', 'enablecvar', 'disablecvar', 'maxchars', 'maxpaintchars', 'invertyesno')
# the cvars the presets of the row "3D Sound" set (uiSpatialPresets in codemp/ui/ui_main.c)
SOUND_PRESET_CVARS = ('v_spatialreflections', 'v_spatialpaths', 'v_spatialsources')

TYPES = {'yesno': 'ITEM_TYPE_YESNO', 'slider': 'ITEM_TYPE_SLIDER', 'multi': 'ITEM_TYPE_MULTI', 'multistr': 'ITEM_TYPE_MULTI',
         'edit': 'ITEM_TYPE_EDITFIELD',
         'secret': 'ITEM_TYPE_EDITFIELD', 'bind': 'ITEM_TYPE_BIND'}
SETTINGS = ('item_type_yesno', 'item_type_slider', 'item_type_multi', 'item_type_editfield', 'item_type_numericfield',
            'item_type_bind', 'item_type_button', '1', '4', '9', '10', '11', '12', '13')

# script commands that showed and marked the tabs of the old menus, with the number of their arguments
GONE_COMMANDS = {'show': 1, 'hide': 1, 'setitemcolor': 6, 'setfocus': 1}
KEPT_ITEMS = ('applychanges',)       # the button a changed video setting brings up


def items(m):
    return [e for e in m if e.k == 'itemdef']


def name_of(b):
    n = mf.get(b, 'name')
    return mf.unquote(n[0]).lower() if n else ''


def group_of(b):
    return (mf.get(b, 'group') or [''])[0].lower()


def cvar_of(b):
    c = mf.get(b, 'cvar') or mf.get(b, 'cvarfloat')
    return mf.unquote(c[0]).lower() if c else ''


def quoted(s):
    return '"%s"' % s


def word(text):
    """A text of the tables above as a menu file names it: one of the game (@MENUS_...), or one of texts.py."""
    return text if text.startswith('@') else ref(text)


def item(name, rect, *props):
    b = [Entry('name', [name]), Entry('rect', [mf.fmt(v) for v in rect]), Entry('visible', ['1'])]
    for key, *args in props:
        if key in ('action', 'cvarFloatList', 'cvarStrList'):
            b.append(Entry(key, [], list(args[0])))
        else:
            b.append(Entry(key, [str(a) for a in args]))
    return Entry('itemDef', [], b)


def fill(name, rect, color, *more):
    return item(name, rect, ('style', 'WINDOW_STYLE_FILLED'), ('backcolor', *color), ('decoration',), *more)


def panel_item(name, rect, fill_=SOFT, edge=SOFT_EDGE, radius=4, *more):
    return item(name, rect, ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *fill_), ('bordercolor', *edge), ('radius', radius),
                ('decoration',), *more)


def text_item(name, rect, text, scale, color, *more):
    return item(name, rect, ('text', text), ('font', FONT), ('textscale', mf.fmt(scale)), ('forecolor', *color), *more)


def centered(rect, scale):
    """The properties that put a text on the middle of a rectangle."""
    return (('textalign', 'ITEM_ALIGN_CENTER'), ('textalignx', mf.fmt(rect[2] / 2)),
            ('textaligny', mf.fmt((rect[3] - 18.0 * scale) / 2)))


def no_video_warning(words):
    """A script without "defer VideoSetup videowarningMenu": the screen of the redesign throws away what Apply did not
    keep when it closes (Menu_ChangesClose in ui_shared.c), so there is nothing to ask about."""
    out, i = [], 0
    while i < len(words):
        if words[i].lower() == 'defer' and i + 2 < len(words) and words[i + 1].lower() == 'videosetup':
            i += 3
            while i < len(words) and words[i] in (mf.NL, ';'):
                i += 1
            continue
        out.append(words[i])
        i += 1
    return out


def clean(words):
    """A script without the commands that showed, hid and marked the tabs of the old menu."""
    out, i = [], 0
    while i < len(words):
        w = words[i]
        k = w.lower().rstrip(';')
        n = GONE_COMMANDS.get(k)
        if w == mf.NL or n is None or w.endswith(';'):
            out.append(w)
            i += 1
            continue
        args = words[i + 1:i + 1 + n]
        if k in ('show', 'hide') and args and args[0].lower().rstrip(';') in KEPT_ITEMS:
            out.extend(words[i:i + 1 + n])
            i += 1 + n
            continue
        closed = bool(args) and args[-1].endswith(';')
        i += 1 + n
        if not closed and i < len(words) and words[i] == ';':
            i += 1
    while out and out[0] in (mf.NL, ';'):
        out.pop(0)
    # (the sound of a click was named without quotes in many rows of the game: the menu reader takes such a path
    # apart at its slashes, and the row made no sound and three lines in the console)
    for i, w in enumerate(out[:-1]):
        if w.lower() == 'play' and '/' in out[i + 1] and not out[i + 1].startswith('"'):
            end = ';' if out[i + 1].endswith(';') else ''
            out[i + 1] = '"%s"%s' % (out[i + 1].rstrip(';'), end)
    return out


def translated(block):
    """The texts of an item of the old menu that this tree wrote in English, as references into texts.py."""
    for key in ('text', 'desctext'):
        e = mf.find(block, key)
        if e and e.args:
            e.args[0] = texts.old(e.args[0])
    for key in ('cvarfloatlist', 'cvarstrlist'):
        e = mf.find(block, key)
        if e and isinstance(e.block, list):
            # names and values take turns
            n = 0
            for i, w in enumerate(e.block):
                if w in (mf.NL, ',', ';'):
                    continue
                if n % 2 == 0:
                    e.block[i] = texts.old(w)
                n += 1


def as_row(block, page, y, L):
    """The properties that make a setting a row of the list of a page."""
    x, _, w, _ = L.list
    for key in ('rect', 'page', 'scroll', 'row', 'font', 'textscale', 'forecolor', 'visible', 'descpic'):
        mf.drop(block, key)
    pic = PICTURES.get(cvar_of(block))
    if pic:
        block.append(Entry('descPic', [quoted('%s/%s' % (PICTURE_DIR, pic[0])), pic[1], pic[2]]))
    secret = name_of(block).startswith('vision_secret')
    block += [Entry('rect', [mf.fmt(v) for v in (x, y, w, ROW_H)]), Entry('page', [str(page)]), Entry('scroll', ['1']),
              Entry('row', ['2' if secret else '1']), Entry('font', [FONT]), Entry('textscale', [mf.fmt(ROW_SCALE)]),
              Entry('forecolor', list(TEXT)), Entry('visible', ['1'])]


def old_rows(m, group, only=None, skip=()):
    return [needs(b) for b in _old_rows(m, group, only, skip)]


def _old_rows(m, group, only=None, skip=()):
    """The settings of a group of the old menu, as new items."""
    found = []
    for e in items(m):
        b = e.block
        kind = (mf.get(b, 'type') or [''])[0].lower()
        if group_of(b) != group or kind not in SETTINGS or mf.get(b, 'text') is None:
            continue
        ident = (cvar_of(b), name_of(b))
        if only is not None and not set(ident) & set(only):
            continue
        if set(ident) & set(skip):
            continue
        new = [Entry(x.key, list(x.args), list(x.block) if x.block is not None else None) for x in b if x.k in KEEP]
        act = mf.find(new, 'action')
        if act and isinstance(act.block, list):
            act.block = clean(act.block)
        translated(new)
        found.append((ident, new))
    if only is not None:
        found.sort(key=lambda f: min(only.index(i) for i in f[0] if i in only))
    return [new for _, new in found]


# placeholder for the number of a page of its own, which is known after the tabs (build)
PAGE_MARK = '@@PAGE_%s@@'


def open_row(spec):
    """A button among the rows that opens a page of its own (PAGES)."""
    _, text, page, about = spec
    b = [Entry('name', ['vision_open_' + page]), Entry('type', ['ITEM_TYPE_BUTTON']), Entry('text', [ref(text)]),
         Entry('descText', [ref(about)]), Entry('action', [], list(CLICK) + ['setpage', PAGE_MARK % page, ';'])]
    need = OPEN_NEEDS.get(page)
    if need:
        b += [Entry('cvarTest', [quoted(need[0])]), Entry('disableCvar', [], [quoted(v) for v in need[1]])]
    return b


def music_page(page, back, L):
    """The players of music (FEEDER_MUSICPLAYERS of codemp/ui/ui_main.c): a click ticks one for v_shareMusicPlayers."""
    x, y, w, h = L.list
    rect_back = (x, y + h - 26, 110, 24)
    return [
        text_item('vision_music_title', (x + 2, y + 2, w - 4, 22), ref('Players of My Music'), 0.8, BRIGHT, ('decoration',),
                  ('page', page)),
        text_item('vision_music_about1', (x + 2, y + 30, w - 4, 16), ref('Click a player to tick it, or to take the tick away.'), 0.56,
                  TEXT, ('decoration',), ('page', page)),
        text_item('vision_music_about2', (x + 2, y + 46, w - 4, 16), ref('Only the songs of ticked players are shown to the others.'),
                  0.56, DIM, ('decoration',), ('page', page)),
        item('vision_music_list', (x, y + 70, w, h - 104), ('type', 'ITEM_TYPE_LISTBOX'), ('style', 'WINDOW_STYLE_PANEL'),
             ('elementwidth', 120), ('elementheight', 20), ('font', FONT), ('textscale', '0.59'), ('elementtype', 'LISTBOX_TEXT'),
             ('feeder', 'FEEDER_MUSICPLAYERS'), ('textalign', 3), ('textaligny', 24), ('bordercolor', *(ACCENT[:3] + ['0.16'])),
             ('outlinecolor', *(ACCENT[:3] + ['0.22'])), ('forecolor', *TEXT), ('backcolor', '0', '0', '0', '0.30'), ('radius', 4),
             ('page', page)),
        text_item('vision_music_back', rect_back, '@MENUS_BACK', 0.62, ON_ACCENT, ('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_PANEL'),
                  ('radius', 3.2), ('caps', 1), ('backcolor', *ACCENT), ('bordercolor', *ACCENT),
                  ('descText', '@MENUS_BACK'), ('action', list(CLICK) + ['setpage', str(back), ';']), ('page', page),
                  *centered(rect_back, 0.62)),
    ]


def menu_row(spec):
    """A button among the rows that opens a window (ui/jamp/changelog.menu and the like)."""
    _, text, menu, about = spec
    return [Entry('name', ['vision_menu_' + menu]), Entry('type', ['ITEM_TYPE_BUTTON']), Entry('text', [ref(text)]),
            Entry('descText', [ref(about)]), Entry('action', [], list(CLICK) + ['open', menu, ';'])]


def exec_row(spec):
    """A button among the rows that runs a console command and closes the in-game menus: a window of the cgame."""
    _, text, command, about = spec
    return [Entry('name', ['vision_exec_' + command.lower()]), Entry('type', ['ITEM_TYPE_BUTTON']), Entry('text', [ref(text)]),
            Entry('descText', [ref(about)]), Entry('action', [], list(CLICK) + ['exec', quoted(command), ';', 'uiScript', 'closeingame', ';'])]


def pick_row(spec):
    """A button among the rows that shows the model its cvar holds and opens the model picker for that cvar."""
    _, text, cvar, about = spec
    return [Entry('name', ['vision_pick_' + cvar.lower()]), Entry('type', ['ITEM_TYPE_BUTTON']), Entry('text', [ref(text)]),
            Entry('descText', [ref(about)]), Entry('cvar', [quoted(cvar)]),
            Entry('action', [], list(CLICK) + ['setcvar', 'ui_modelPickTarget', cvar, ';', 'open', 'modelpick_popmenu', ';'])]


# Rows that do nothing while another setting is off: greyed out (cvarTest and disableCvar, Item_Off in
# codemp/ui/ui_shared.c), and the pane says which row they need. By the cvar of the row: the cvar it hangs on and the
# values of that one that grey it out.
NEEDS = {
    'tay_bloomintensity': ('tay_bloom', ('0',)),
    'tay_bloomthreshold': ('tay_bloom', ('0',)),
    'v_panellight': ('cg_shadows', ('0', '1')),
    'v_raytracing': ('cg_shadows', ('0', '1')),
    'v_ssr': ('v_pbr', ('0',)),
    'v_automaterials': ('v_pbr', ('0',)),
    'v_tessellation': ('v_pbr', ('0',)),
    'v_parallax': ('v_pbr', ('0',)),
    'v_exposure': ('v_tonemap', ('0',)),
    'v_fxblast': ('v_screenFx', ('0',)),
    'v_soundtinnitus': ('v_screenFx', ('0',)),
    'v_fxheat': ('v_screenFx', ('0',)),
    'v_fxhit': ('v_screenFx', ('0',)),
    'v_fxwater': ('v_screenFx', ('0',)),
    'v_fxforce': ('v_screenFx', ('0',)),
    'v_fxsaber': ('v_screenFx', ('0',)),
    'v_gore': ('v_slice', ('0',)),
    'v_slicetime': ('v_slice', ('0',)),
    'v_saberscartime': ('v_saberScars', ('0',)),
    'v_saberscarfx': ('v_saberScars', ('0',)),
    'v_spatialgpu': ('v_spatialEcho', ('1',)),
    'v_spatialsources': ('v_spatialEcho', ('1',)),
    'v_boomboxvolume': ('v_boomboxes', ('0',)),
    'v_downloadreview': ('cl_allowDownload', ('0',)),
    'v_downloadkeep': ('cl_allowDownload', ('0',)),
    'v_downloadhttp': ('cl_allowDownload', ('0',)),
    'v_bubblerange': ('v_chatBubbles', ('0',)),
    'v_selectoutline': ('v_selectPlayers', ('0',)),
    'v_scorespick': ('v_selectPlayers', ('0',)),
    'tay_notifywords': ('tay_notify', ('0',)),
    'v_menu3dscale': ('v_immersiveMenu', ('0',)),
    'tay_timermsec': ('cg_drawTimer', ('0',)),
    'tay_timercountdown': ('cg_drawTimer', ('0',)),
    'v_scopewheelzoom': ('v_scope', ('0',)),
    'v_motionthreshold': ('v_scope', ('0',)),
    'tay_startgoal': ('tay_speedometer', ('0',)),
    'tay_speedometersize': ('tay_speedometer', ('0',)),
    'tay_speedometerjumps': ('tay_speedometer', ('0',)),
    'tay_spechudscale': ('tay_specHud', ('0',)),
    'tay_pitchhudangle': ('tay_pitchHud', ('0',)),
    'tay_strafetraillife': ('tay_strafeTrail', ('0',)),
    'tay_movementkeyssize': ('tay_movementKeys', ('0',)),
    'tay_jumpgoal': ('tay_speedometer', ('0',)),
}


# the same for a button that opens a page of its own (it has no cvar), by that page
OPEN_NEEDS = {'musicplayers': ('v_shareMusic', ('0',))}


def needs(b):
    """The row greyed out while the setting it hangs on is off (NEEDS)."""
    need = NEEDS.get(cvar_of(b))
    if need and not mf.get(b, 'cvartest'):
        parent, off = need
        b.append(Entry('cvarTest', [quoted(parent)]))
        b.append(Entry('disableCvar', [], [quoted(v) for v in off]))
    return b


def new_row(spec):
    """A setting the old menus did not have."""
    return needs(_new_row(spec))


def _new_row(spec):
    kind, text, cvar = spec[:3]
    if kind == 'open':
        return open_row(spec)
    if kind == 'menu':
        return menu_row(spec)
    if kind == 'pick':
        return pick_row(spec)
    if kind == 'exec':
        return exec_row(spec)
    if kind == 'bit':
        # one bit of the cvar, on while the bit is clear (cp_pluginDisable: a set bit turns a feature off)
        return [Entry('name', ['vision_bit_%s_%d' % (cvar.lower(), spec[3])]), Entry('type', ['ITEM_TYPE_YESNO']),
                Entry('text', [ref(text)]), Entry('descText', [ref(spec[-1])]), Entry('cvar', [quoted(cvar)]),
                Entry('cvarBit', [str(spec[3])]), Entry('invertyesno', ['1']), Entry('action', [], list(CLICK))]
    b = [Entry('name', ['vision_%s_%s' % (kind, cvar.lower().replace(' ', '_').replace('+', ''))]), Entry('type', [TYPES[kind]]),
         Entry('text', [ref(text)]), Entry('descText', [ref(spec[-1])])]
    if kind == 'slider':
        b.append(Entry('cvarfloat', [quoted(cvar)] + [mf.fmt(v) for v in spec[3:6]]))
    else:
        b.append(Entry('cvar', [quoted(cvar)]))
    if kind == 'multi':
        words = []
        for name, value in spec[3]:
            words += [ref(name) if name in texts.TR else quoted(name), mf.fmt(value)]
        b.append(Entry('cvarFloatList', [], words))
    elif kind == 'multistr':
        words = []
        for name, value in spec[3]:
            words += [ref(name) if name in texts.TR else quoted(name), quoted(value)]
        b.append(Entry('cvarStrList', [], words))
    elif kind in ('edit', 'secret'):
        b += [Entry('maxChars', [str(spec[3])]), Entry('maxPaintChars', ['24'])]
    action = list(CLICK)
    if cvar.lower() in SOUND_PRESET_CVARS:
        # the row "3D Sound" says which preset the cvars are (UI_GetSoundSetup), also after this one changed
        action += ['uiScript', 'getsoundsetup', ';']
    if cvar == 'v_quality':
        # the preset sets its settings (UI_Update in codemp/ui/ui_main.c)
        action += ['uiScript', 'update', 'v_quality', ';']
    if cvar == 'v_updateChannel':
        # the development builds only after the warning of channel_page (UI_RunMenuScript sets it back and opens it)
        action += ['uiScript', 'updateChannel', PAGE_MARK % 'updatechannel', ';']
    b.append(Entry('action', [], action))
    return b


def page_items(m, page, content, L, folds):
    """The items of one page: its rows one under the other. folds: the numbers the headings of the screen have so far,
    a click on a heading folds its rows away ("fold", Menu_ListLayout in codemp/ui/ui_shared.c)."""
    out = []
    x, y, w, h = L.list
    for entry in content:
        kind = entry[0]
        if kind == 'head':
            folds.append(len(folds) + 1)
            out.append(text_item('vision_head', (x + 2, y, w - 4, ROW_H), word(entry[1]), 0.54, DIM, ('textaligny', 9), ('caps', 1),
                                 ('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_EMPTY'), ('fold', folds[-1]),
                                 ('action', CLICK), ('page', page), ('scroll', 1)))
            out.append(fill('vision_headline', (x, y + ROW_H - 1, w, 0.67), PANEL_EDGE, ('page', page), ('scroll', 1)))
            y += ROW_H
        elif kind == 'old':
            for b in old_rows(m, entry[1], entry[2] if len(entry) > 2 else None, entry[3] if len(entry) > 3 else ()):
                as_row(b, page, y, L)
                out.append(Entry('itemDef', [], b))
                y += ROW_H
        elif kind == 'mods':
            # a list of folders and a button: no rows
            lists = [e for e in items(m) if group_of(e.block) == 'mods' and (mf.get(e.block, 'type') or [''])[0] == 'ITEM_TYPE_LISTBOX']
            load = [e for e in items(m) if name_of(e.block) == 'loadmod']
            if not lists or not load:
                return []
            b = lists[0].block
            mf.put(b, 'rect', mf.fmt(x), mf.fmt(y), mf.fmt(w), mf.fmt(h - 34))
            mf.put(b, 'visible', 1)
            mf.put(b, 'page', page)
            out.append(lists[0])
            b = load[0].block
            rect = (x, y + h - 24, 130, 22)
            mf.put(b, 'rect', *[mf.fmt(v) for v in rect])
            for key, *args in (('visible', 1), ('page', page), ('font', FONT), ('textscale', '0.62'), ('caps', 1), ('forecolor', *ON_ACCENT),
                               ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *ACCENT),
                               ('bordercolor', *ACCENT), ('radius', 3.2)) + centered(rect, 0.62):
                mf.put(b, key, *args)
            act = mf.find(b, 'action')
            act.block = clean(act.block)
            out.append(load[0])
        else:
            b = new_row(entry)
            as_row(b, page, y, L)
            out.append(Entry('itemDef', [], b))
            y += ROW_H
    return out


def bar_button(name, x, w, text, desc, action, L, *more):
    rect = (x, L.bar_y, w, L.bar_h)
    return text_item(name, rect, text, 0.6, TEXT, ('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_EMPTY'), ('caps', 1),
                     ('descText', desc), ('action', action), *centered(rect, 0.6), *more)


def channel_page(page, back, L):
    """The warning before the development builds (the row "Update Channel" opens it). Its button sets the cvar."""
    x, y, w, _ = L.list
    rect_no, rect_yes = (x + 20, y + 170, 150, 24), (x + 190, y + 170, 170, 24)
    pill = (('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_PANEL'), ('radius', 3.2), ('caps', 1), ('page', page))
    lines = ('Development builds are early test versions.', 'They can crash, corrupt your configs or not work on some servers.',
             'You can switch back to Stable at any time.')
    out = [text_item('vision_channel_title', (x + 20, y + 24, w - 40, 24), '@MENUS_WARNING', 1.1, WARM, ('decoration',), ('page', page))]
    for n, line in enumerate(lines):
        out.append(text_item('vision_channel%d' % (n + 1), (x + 20, y + 62 + n * 18, w - 40, 16), ref(line), 0.7, DIM if n == 2 else TEXT,
                             ('decoration',), ('page', page)))
    out += [
        text_item('vision_channel_no', rect_no, ref('Stay on Stable'), 0.64, TEXT, *pill, ('backcolor', *NONE),
                  ('bordercolor', *CONTROL_EDGE), ('descText', ref('Keep the releases.')),
                  ('action', list(CLICK) + ['setpage', str(back), ';']), *centered(rect_no, 0.64)),
        text_item('vision_channel_yes', rect_yes, ref('Switch to Development'), 0.64, ON_ACCENT, *pill,
                  ('backcolor', *ACCENT), ('bordercolor', *ACCENT),
                  ('descText', ref('Update to the development builds from now on.')),
                  ('action', list(CLICK) + ['setcvar', 'v_updateChannel', 'dev', ';', 'setpage', str(back), ';']),
                  *centered(rect_yes, 0.64)),
    ]
    return out


def defaults_page(m, page, L):
    """What the old menu asked before it set everything back, on a page of its own: the button at the bottom opens it."""
    yes = next((e for e in items(m) if name_of(e.block) == 'default_yes'), None)
    if not yes:
        return []
    x, y, w, _ = L.list
    act = clean(mf.find(yes.block, 'action').block)
    rect_yes, rect_no = (x + 150, y + 150, 110, 24), (x + 20, y + 150, 110, 24)
    pill = (('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_PANEL'), ('radius', 3.2), ('caps', 1), ('page', page))
    return [
        text_item('vision_warning', (x + 20, y + 24, w - 40, 24), '@MENUS_WARNING', 1.1, WARM, ('decoration',), ('page', page)),
        text_item('vision_warning1', (x + 20, y + 62, w - 40, 16), '@MENUS_THIS_WILL_SET_ALL_GAME', 0.7, TEXT, ('decoration',),
                  ('page', page)),
        text_item('vision_warning2', (x + 20, y + 80, w - 40, 16), '@MENUS_TO_THEIR_FACTORY_SETTINGS', 0.7, TEXT, ('decoration',),
                  ('page', page)),
        text_item('vision_warning3', (x + 20, y + 110, w - 40, 16), '@MENUS_VID_RESTART3', 0.7, DIM, ('decoration',), ('page', page)),
        text_item('default_no', rect_no, '@MENUS_NO', 0.64, TEXT, *pill, ('backcolor', *NONE),
                  ('bordercolor', *CONTROL_EDGE), ('descText', '@MENUS_DO_NOT_RESET_DEFAULT'), ('tab', 1), ('action', CLICK),
                  *centered(rect_no, 0.64)),
        text_item('default_yes', rect_yes, '@MENUS_YES', 0.64, ON_ACCENT, *pill, ('backcolor', *ACCENT),
                  ('bordercolor', *ACCENT), ('descText', '@MENUS_USE_DEFAULT_SETTINGS'), ('action', act),
                  *centered(rect_yes, 0.64)),
    ]


def build(m, name, ingame, nav):
    """Makes the menu `m` (after the rules of theme.py) the options screen of the table that belongs to its file.
    nav: what the caller has for the top of a page outside a game (the bar with the sections)."""
    L = Layout(ingame, rail=True)
    screen = SCREENS[name]
    setup = screen is SETUP
    old = list(m)
    esc = mf.find(m, 'onesc')
    back = clean(list(esc.block)) if esc and isinstance(esc.block, list) else list(CLICK)

    pages = []
    folds = []
    for title, about, content in screen:
        made = page_items(old, len(pages) + 1, content, L, folds)
        if made:
            pages.append((title, about, made))
    new = list(nav)

    # the pages as a list at the left, under the search (Item_Tab_Paint draws a tab with its word at the left as a row)
    new.append(panel_item('vision_rail', L.rail, SOFT, SOFT_EDGE, 5.3))
    for n, (title, about, made) in enumerate(pages):
        rect = (L.tab_x, L.tab_y + n * (L.tab_h + 2), L.tab_w, L.tab_h)
        act = list(CLICK)
        if title == '@MENUS_MODS':
            act += ['uiScript', 'loadMods', ';']
        new.append(text_item('vision_tab%d' % (n + 1), rect, word(title), 0.62, TEXT, ('type', 'ITEM_TYPE_BUTTON'), ('caps', 1),
                             ('style', 'WINDOW_STYLE_EMPTY'), ('tab', n + 1), ('descText', word(about)), ('action', act),
                             ('textalign', 'ITEM_ALIGN_LEFT'), ('textalignx', 9),
                             ('textaligny', mf.fmt((L.tab_h - 18.0 * 0.62) / 2))))

    # the lists, the bar beside them, and what the row under the mouse is for
    for _, _, made in pages:
        new.extend(made)
    x, y, w, h = L.list
    new.append(item('vision_scroll', (x + w + 3, y, 6, h), ('type', 'ITEM_TYPE_PAGESCROLL')))
    px, py, pw, ph = L.pane
    new.append(panel_item('vision_pane', L.pane, SOFT, SOFT_EDGE, 5.3))
    new.append(text_item('vision_about', (px + 12, py + 14, pw - 24, ph - 28), '""', 0.6, BRIGHT, ('type', 'ITEM_TYPE_DESC'),
                         ('decoration',)))
    # the search: at the top of the list of pages. While it has words the list shows the rows of all pages that
    # have them (searchCvar, Menu_ListLayout)
    if setup:
        new.append(text_item('vision_search', L.search, ref('Search'), 0.56, DIM,
                             ('type', 'ITEM_TYPE_EDITFIELD'), ('hint', 1), ('cvar', quoted('v_setupSearch')), ('maxChars', 40),
                             ('maxPaintChars', 16), ('descText', ref('Shows the settings of all pages whose name or description has these words.'))))

    # the bar at the bottom: back at the left, and what else the screen has to offer
    new.append(fill('vision_foot', (0, L.bar_y, L.width, L.bar_h), BAND, *((('wide', 1),) if not ingame else ())))
    new.append(fill('vision_foot_line', (0, L.bar_y, L.width, 0.67), BAR_LINE, *((('wide', 1),) if not ingame else ())))
    # (as wide as their words and one after the other: "flow", Menu_TabsLayout in ui_shared.c)
    bx = L.left - 3
    new.append(bar_button('vision_back', bx, 72, '@MENUS_BACK', '@MENUS_BACK', back, L, ('flow', 1)))
    made = defaults_page(old, len(pages) + 1, L) if setup else []
    if setup:
        if made:
            new.append(bar_button('vision_defaults', bx + 72, 104, '@MENUS_DEFAULTS', '@MENUS_RESTORE_DEFAULT_SETTINGS', CLICK, L,
                                  ('flow', 1), ('tab', len(pages) + 1)))
            new.extend(made)
        # a changed video setting brings up the button that restarts the video with it
        apply = next((e for e in items(old) if name_of(e.block) == 'applychanges'), None)
        if apply:
            rect = (L.right - 128, L.bar_y + 6, 128, L.bar_h - 12)
            # (it does what the "yes" of the old menu did after its question)
            yes = next((e for e in items(old) if name_of(e.block) == 'vidrestart_yes'), None)
            act = clean(list(mf.find(yes.block, 'action').block)) if yes else CLICK + ['uiScript', 'updatevideosetup', ';']
            new.append(text_item('applyChanges', rect, '@MENUS_APPLY_CHANGES', 0.6, ON_ACCENT, ('type', 'ITEM_TYPE_BUTTON'),
                                 ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *ACCENT),
                                 ('bordercolor', *ACCENT), ('radius', 3), ('caps', 1),
                                 ('descText', ref('Restart the video with these settings.')),
                                 ('action', act), *centered(rect, 0.6)))
            mf.put(new[-1].block, 'visible', 0)
    else:
        rect = (L.right - 300, L.bar_y, 300, L.bar_h)
        new.append(text_item('vision_hint', rect, ref('Enter or click: change the key. Backspace: clear it.'), 0.5, DIM,
                             ('decoration',), ('textalign', 'ITEM_ALIGN_RIGHT'), ('textalignx', 300),
                             ('textaligny', mf.fmt((L.bar_h - 9.0) / 2))))

    # the pages of their own that buttons among the rows open: after the tabs and the page of the defaults
    if setup:
        first = len(pages) + 1 + (1 if made else 0)
        # (two pages of their own follow: the last must stay under PAGE_SEARCH)
        assert first + 1 < PAGE_SEARCH, 'Setup has %d pages, page %d is the search' % (first + 1, PAGE_SEARCH)
        chat = next(n for n, (title, _, _) in enumerate(pages) if title == 'Chat & Social') + 1
        updates = next(n for n, (title, _, _) in enumerate(pages) if title == 'VisionJK') + 1
        new.extend(music_page(first, chat, L))
        new.extend(channel_page(first + 1, updates, L))
        marks = {PAGE_MARK % 'musicplayers': str(first), PAGE_MARK % 'updatechannel': str(first + 1)}
        for e in new:
            act = mf.find(e.block, 'action') if e.k == 'itemdef' else None
            if act and isinstance(act.block, list):
                act.block = [marks.get(w, w) for w in act.block]
    m[:] = [e for e in m if e.k != 'itemdef'] + new
    for key in ('onopen', 'onclose', 'onesc'):
        e = mf.find(m, key)
        if e and isinstance(e.block, list):
            e.block = clean(e.block)
    if setup:
        # The old menu read the 3D sound of the engine into its entry when the page of the sound was opened
        # (uiScript getsoundsetup in the action of that tab, which went with the tabs). Here all pages are one
        # screen, so it is read when the screen opens. Without it the entry said "Off" after every start of the
        # game, whatever the engine had, and looked as if nothing had been saved.
        e = mf.find(m, 'onopen')
        if e and isinstance(e.block, list):
            e.block = ['uiScript', 'getsoundsetup', mf.NL] + e.block
    mf.put(m, 'scrollRect', *[mf.fmt(v) for v in L.list])
    mf.put(m, 'scrollStep', ROW_H)
    if folds:
        mf.put(m, 'foldCvar', 'v_setupFolds' if setup else 'v_controlsFolds')
    if setup:
        # (Menus_Activate empties it when the screen opens: a search is over then)
        mf.put(m, 'searchCvar', 'v_setupSearch')
    if ingame:
        window_frame(m, L)


def window_frame(m, L):
    """In a game a screen is a window under the bar of the in-game menu: the menu itself is its panel."""
    mf.put(m, 'rect', *[mf.fmt(v) for v in L.menu])
    mf.put(m, 'style', 'WINDOW_STYLE_PANEL')
    mf.put(m, 'backcolor', *WINDOW)
    mf.put(m, 'bordercolor', *PANEL_EDGE)
    mf.put(m, 'radius', 6)
    mf.put(m, 'shadow', 14)
    mf.drop(m, 'border')
    mf.drop(m, 'bordersize')
    mf.drop(m, 'background')


# ---- the redesign of 2026-11-02: Setup and Controls as the board "Setup, decluttered" of the canvas VisionJK Settings,
# in the pixels of the canvas (canvas.py, "canvas" of the menu)

# parts whose settings were shown only with all settings ("advanced 1"). The switch Essentials / All Settings went
# on their word of 2026-11-14 ("its just confusing"): every setting shows, these stay empty
ADVANCED_HEADS = set()
ADVANCED_CVARS = set()


def page_sections(m, content, folds):
    """The parts of one page: [(heading or None, advanced, [setting blocks])], or ('mods', list, button) for the page
    of the mods. folds: the numbers the headings of the screen have so far."""
    out = []
    for entry in content:
        kind = entry[0]
        if kind == 'head':
            out.append([entry[1], entry[1] in ADVANCED_HEADS, []])
            continue
        if kind == 'mods':
            lists = [e for e in items(m) if group_of(e.block) == 'mods' and (mf.get(e.block, 'type') or [''])[0] == 'ITEM_TYPE_LISTBOX']
            load = [e for e in items(m) if name_of(e.block) == 'loadmod']
            return ('mods', lists[0] if lists else None, load[0] if load else None)
        if not out:
            out.append([None, False, []])
        if kind == 'old':
            out[-1][2] += old_rows(m, entry[1], entry[2] if len(entry) > 2 else None, entry[3] if len(entry) > 3 else ())
        else:
            out[-1][2].append(new_row(entry))
    return [s for s in out if s[2]]


def canvas_row(block, page, rect, column, advanced):
    """A setting as a row of a card ("row 1", "scroll 1", "column <n>"), at the sizes of the board."""
    for key in ('rect', 'page', 'scroll', 'row', 'font', 'textscale', 'forecolor', 'visible', 'descpic', 'column', 'advanced'):
        mf.drop(block, key)
    pic = PICTURES.get(cvar_of(block))
    if pic:
        block.append(Entry('descPic', [quoted('%s/%s' % (PICTURE_DIR, pic[0])), pic[1], pic[2]]))
    secret = name_of(block).startswith('vision_secret')
    block += [Entry('rect', [mf.fmt(v) for v in rect]), Entry('page', [str(page)]), Entry('scroll', ['1']),
              Entry('row', ['2' if secret else '1']), Entry('font', [FONT]), Entry('textscale', [canvas.scale(17)]),
              Entry('forecolor', list(TEXT)), Entry('visible', ['1']), Entry('column', [str(column)])]
    if advanced or cvar_of(block) in ADVANCED_CVARS:
        block.append(Entry('advanced', ['1']))
    return Entry('itemDef', [], block)


def card_page(page, where, kicker, title, lines, body, buttons):
    """A page of a screen with a canvas that a button opens (the defaults, the players of music, the update channel), as
    the board "Dialogs" draws a dialog: on a card, a small heading in capitals, a title, lines of words (muted: True
    for the dimmer one), optionally an item under them (item, height), the buttons at the bottom right of the card
    (name, words, action, desc, primary, more props)."""
    import canvas as cv
    x, y, w = where
    out = []
    ty = y + 24
    if kicker:
        out.append(cv.text('vision_card_kicker', (x + 28, ty, w - 56, 18), kicker, 12, cv.MUTED, 'left', 0, canvas.BOLD, ('caps', 1),
                           ('decoration',), ('page', page)))
        ty += 26
    out.append(cv.text('vision_card_title', (x + 28, ty, w - 56, 34), title, 24, BRIGHT, 'left', 0, FONT, ('decoration',), ('page', page)))
    ty += 46
    for words, muted in lines:
        out.append(cv.text('vision_card_line', (x + 28, ty, w - 56, 22), words, 15, cv.MUTED if muted else TEXT, 'left', 0, FONT,
                           ('decoration',), ('page', page)))
        ty += 26
    if body:
        e, high = body
        ty += 8
        mf.put(e.block, 'rect', *[mf.fmt(v) for v in (x + 28, ty, w - 56, high)])
        mf.put(e.block, 'page', page)
        out.append(e)
        ty += high
    ty += 24
    bx = x + w - 28
    for name, words, action, desc, primary, more in reversed(buttons):
        bw = 220 if primary else 180
        bx -= bw
        out.append(cv.button(name, (bx, ty, bw, 44), words, action, 15, 'primary' if primary else 'outline', desc, ('page', page), *more))
        bx -= 12
    h = ty + 44 + 28 - y
    out.insert(0, cv.panel('vision_card', (x, y, w, h), cv.CARD, cv.CARD_EDGE, 10, ('page', page)))
    return out


def build_canvas(m, name, ingame):
    """Makes the menu `m` the options screen of its table as the board draws it: the pages and the search at the left,
    the title of the page and the switch Essentials / All Settings over the settings, the parts of a page as cards in
    two columns, what the row under the mouse is for and the settings the screen changed at the right, and the bar at
    the bottom with Back, Defaults, Revert and Apply."""
    import canvas as cv
    screen = SCREENS[name]
    setup = screen is SETUP
    old = list(m)
    esc = mf.find(m, 'onesc')
    back = no_video_warning(clean(list(esc.block))) if esc and isinstance(esc.block, list) else list(CLICK)
    w = cv.IN_W - 80 if ingame else cv.W
    top = 0 if ingame else cv.HEAD_H
    bottom = (cv.IN_H - 110 - cv.FOOT_H) if ingame else cv.H - cv.FOOT_H
    main_x, main_w = cv.RAIL_W, w - cv.RAIL_W - cv.PANE_W
    list_x, list_y = main_x + 36, top + 120
    list_w, list_h = main_w - 72, bottom - list_y
    # (the cards fill the list: as much room left of them as right of them, the bar in the middle of the room at the right)
    col_w = (list_w - cv.CARD_GAP) / 2.0
    pane_x = w - cv.PANE_W
    wide = () if ingame else (('wide', 1),)

    new = []
    if not ingame:
        new += cv.header('setup_menu' if setup else 'controlsMenu')

    # the pages as a list at the left, under the search
    new += [cv.fill('vision_rail', (0, top, cv.RAIL_W, bottom - top), cv.RAIL),
            cv.fill('vision_rail_line', (cv.RAIL_W - 1, top, 1, bottom - top), cv.LINE)]
    search_cvar = 'v_setupSearch' if setup else 'v_controlsSearch'
    if setup:
        hint, about_search = ref('Search all settings'), ref('Shows the settings of all pages whose name or description has these words.')
    else:
        hint, about_search = ref('Search actions or keys'), ref('Shows the actions of all pages whose name or key has these words.')
    new.append(cv.item('vision_search', (20, top + 28, 220, 44), ('type', 'ITEM_TYPE_EDITFIELD'), ('text', hint),
                       ('font', FONT), ('textscale', cv.scale(15)), ('forecolor', *cv.NAV_TEXT), ('textalignx', 16),
                       ('textaligny', mf.fmt((44 - 15) / 2.0)), ('hint', 1), ('cvar', quoted(search_cvar)), ('maxChars', 40),
                       ('maxPaintChars', 22), ('descText', about_search)))
    tabs_y = top + 92
    # over the list while a search is on: "Search" (the titles of the pages are on their pages, which a search leaves)
    new.append(cv.text('vision_search_title', (main_x + 36, top + 28, main_w - 380, 41), ref('Search'), 30, BRIGHT, 'left', 0, FONT,
                       ('caps', 1), ('decoration',), ('page', PAGE_SEARCH)))

    pages, folds, made_pages = [], [], []
    for title, about, content in screen:
        secs = page_sections(old, content, folds)
        if secs:
            pages.append((title, about, secs))
    for n, (title, about, secs) in enumerate(pages):
        page = n + 1
        act = list(CLICK)
        if title == '@MENUS_MODS':
            act += ['uiScript', 'loadMods', ';']
        counted = not setup and not isinstance(secs, tuple)
        # (its name as far from the right as from the left, or clear of the count of the page: 14 from the right,
        # two digits of 12, 10 between)
        new.append(cv.text('vision_tab%d' % page, (20, tabs_y + n * 50, 220, 46), word(title), 16, cv.SOFT_TEXT, 'left', 16, FONT,
                           ('type', 'ITEM_TYPE_BUTTON'), ('caps', 1), ('style', 'WINDOW_STYLE_EMPTY'), ('tab', page),
                           ('descText', word(about)), ('action', act), ('textRoom', 220 - 16 - (14 + 16 + 10 if counted else 16))))
        if counted:
            # how many actions the page has, at the right of its tab
            count = sum(len(rows) for _, _, rows in secs)
            new.append(cv.text('vision_tabcount%d' % page, (20, tabs_y + n * 50, 220, 46), '"%d"' % count, 12, cv.MUTED, 'right', 14,
                               FONT, ('decoration',)))
        # the title of the page over its settings
        new.append(cv.text('vision_title%d' % page, (main_x + 36, top + 28, main_w - 380, 41), word(title), 30, BRIGHT, 'left', 0, FONT,
                           ('caps', 1), ('decoration',), ('page', page)))
        new.append(cv.text('vision_subtitle%d' % page, (main_x + 36, top + 75, main_w - 380, 22), word(about), 16, cv.MUTED, 'left', 0,
                           FONT, ('decoration',), ('page', page)))

        if isinstance(secs, tuple):
            # the mods: a list of folders and a button, over the width of the settings
            _, lst, load = secs
            if lst:
                b = lst.block
                mf.put(b, 'rect', mf.fmt(list_x), mf.fmt(list_y), mf.fmt(list_w), mf.fmt(list_h - 64))
                for key, *args in (('visible', 1), ('page', page), ('textscale', cv.scale(16)), ('elementheight', 40),
                                   ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *cv.CARD), ('bordercolor', *cv.CARD_EDGE), ('radius', 10)):
                    mf.put(b, key, *args)
                made_pages.append(lst)
            if load:
                b = load.block
                r = (list_x, list_y + list_h - 52, 200, 44)
                act2 = mf.find(b, 'action')
                made_pages.append(cv.button('loadMod', r, '@MENUS_LOAD_MOD', clean(act2.block) if act2 else list(CLICK), 15, 'primary',
                                            None, ('page', page)))
            continue

        # the parts as cards in two columns: each into the column that is shorter so far
        heights = [0.0, 0.0]
        placed = []
        for head, adv, rows in secs:
            col = 0 if heights[0] <= heights[1] else 1
            placed.append((col, head, adv, rows))
            heights[col] += (cv.CARD_GAP + cv.CARD_BOTTOM if heights[col] else 0) + cv.CARD_HEAD + cv.ROW * len(rows) + cv.CARD_BOTTOM
        if not setup:
            # the keys: one card over the whole width, ACTION, KEY and SECOND KEY over its columns
            x, cw = list_x, list_w
            folds.append(len(folds) + 1)
            e = cv.text('vision_head', (x, list_y, cw, cv.CARD_HEAD), ref('Action'), 12, cv.MUTED, 'left', cv.CARD_PAD, canvas.BOLD,
                        ('caps', 1), ('fold', folds[-1]), ('page', page), ('scroll', 1), ('column', 0), ('decoration',))
            mf.put(e.block, 'textaligny', mf.fmt(cv.CARD_TEXT_Y - 12 / 2.0))
            made_pages.append(e)
            row_x, row_w = x + cv.CARD_PAD - 12, cw - 2 * (cv.CARD_PAD - 12)
            slot_x = row_x + row_w - 12 - (2 * 190 + 16)
            for k, label in enumerate((ref('Key'), ref('Second key'))):
                e = cv.text('vision_keyhead', (slot_x + k * 206, list_y, 190, cv.CARD_LINE), label, 12, cv.MUTED, 'left', 0, canvas.BOLD,
                            ('caps', 1), ('page', page), ('scroll', 1), ('column', 0), ('cardHead', 1), ('decoration',))
                mf.put(e.block, 'textaligny', mf.fmt(cv.CARD_TEXT_Y - 12 / 2.0))
                made_pages.append(e)
            y = list_y + cv.CARD_HEAD
            for _, _, rows in secs:
                for b in rows:
                    made_pages.append(canvas_row(b, page, (row_x, y, row_w, cv.ROW), 0, False))
                    y += cv.ROW
            continue
        cursor = [list_y, list_y]
        for col, head, adv, rows in sorted(placed, key=lambda p: p[0]):
            x = list_x + col * (col_w + cv.CARD_GAP)
            # (the card above ends CARD_BOTTOM under its last row: the gap between the cards is CARD_GAP, as between the
            # columns)
            gap = cv.CARD_GAP + cv.CARD_BOTTOM if cursor[col] > list_y else 0
            h = cv.CARD_HEAD + gap
            folds.append(len(folds) + 1)
            words = word(head) if head else '""'
            props = [('caps', 1), ('fold', folds[-1]), ('page', page), ('scroll', 1), ('column', col)]
            if head:
                props += [('type', 'ITEM_TYPE_BUTTON'), ('style', 'WINDOW_STYLE_EMPTY'), ('action', list(CLICK))]
            else:
                props += [('decoration',)]
            if adv:
                props.append(('advanced', 1))
            e = cv.text('vision_head', (x, cursor[col], col_w, h), words, HEAD_SIZE, cv.MUTED, 'left', cv.CARD_PAD, canvas.BOLD, *props)
            # (the words stand in the head of the card, under the gap)
            mf.put(e.block, 'textaligny', mf.fmt(gap + cv.CARD_TEXT_Y - HEAD_SIZE / 2.0))
            made_pages.append(e)
            cursor[col] += h
            for b in rows:
                made_pages.append(canvas_row(b, page, (x + cv.CARD_PAD - 12, cursor[col], col_w - 2 * (cv.CARD_PAD - 12), cv.ROW), col, adv))
                cursor[col] += cv.ROW

    new += made_pages
    # (the bar in the margin beside the cards, clear of their edge)
    new.append(cv.item('vision_scroll', (list_x + list_w + 15, list_y, 6, list_h), ('type', 'ITEM_TYPE_PAGESCROLL')))

    # at the right: what the row under the mouse is for, and the settings the screen changed
    new += [cv.fill('vision_pane', (pane_x, top, cv.PANE_W, bottom - top), cv.RAIL),
            cv.fill('vision_pane_line', (pane_x, top, 1, bottom - top), cv.LINE),
            cv.item('vision_about', (pane_x + 28, top + 28, cv.PANE_W - 56, 360), ('type', 'ITEM_TYPE_DESC'), ('text', '""'),
                    ('font', FONT), ('textscale', cv.scale(17)), ('forecolor', *BRIGHT), ('decoration',))]
    if not setup:
        new += [cv.fill('vision_help_line', (pane_x + 28, bottom - 110, cv.PANE_W - 56, 1), cv.CARD_EDGE),
                cv.item('vision_help', (pane_x + 28, bottom - 92, cv.PANE_W - 56, 70), ('type', 'ITEM_TYPE_TEXT'), ('decoration',),
                        ('text', ref('Click a key, then press the new one. Backspace clears it, Esc keeps the old key.')),
                        ('font', FONT), ('textscale', cv.scale(14)), ('forecolor', *cv.MUTED), ('autowrapped',))]
    if setup:
        new += [cv.fill('vision_changes_line', (pane_x + 28, top + 400, cv.PANE_W - 56, 1), cv.CARD_EDGE),
                cv.item('vision_changes', (pane_x + 28, top + 422, cv.PANE_W - 56, bottom - top - 450), ('type', 'ITEM_TYPE_CHANGES'),
                        ('font', FONT), ('textscale', cv.scale(15)))]

    # the bar at the bottom
    new += cv.footer(bottom, w, not ingame)
    fy = bottom + 12
    if setup:
        # (closing the screen throws away what Apply did not keep, Menu_ChangesClose: while something is changed the
        # button says so)
        changed = (('cvarTest', 'v_setupChangesState'),)
        new.append(cv.button('vision_back', (32, fy, 100, 44), '@MENUS_BACK', back, 18, 'plain', '@MENUS_BACK', *changed,
                             ('showCvar', [], ['"0"'])))
        new.append(cv.button('vision_discard', (32, fy, 100, 44), ref('Discard'), back, 18, 'plain',
                             ref('Closes the settings and sets back what you changed. Apply keeps it.'), *changed,
                             ('hideCvar', [], ['"0"'])))
    else:
        new.append(cv.button('vision_back', (32, fy, 100, 44), '@MENUS_BACK', back, 18, 'plain', '@MENUS_BACK'))
    made = defaults_page(old, len(pages) + 1, Layout(ingame)) if setup else []
    if setup:
        if made:
            new.append(cv.fill('vision_foot_sep', (136, fy + 9, 1, 26), cv.EDGE))
            new.append(cv.button('vision_defaults', (140, fy, 140, 44), '@MENUS_DEFAULTS', list(CLICK), 18, 'plain',
                                 '@MENUS_RESTORE_DEFAULT_SETTINGS', ('tab', len(pages) + 1)))
            yes = next((e for e in made if name_of(e.block) == 'default_yes'), None)
            new += card_page(len(pages) + 1, (list_x, list_y, 720), '@MENUS_DEFAULTS', '@MENUS_WARNING',
                             [('@MENUS_THIS_WILL_SET_ALL_GAME', False), ('@MENUS_TO_THEIR_FACTORY_SETTINGS', False), ('@MENUS_VID_RESTART3', True)],
                             None, [('default_no', '@MENUS_NO', list(CLICK), '@MENUS_DO_NOT_RESET_DEFAULT', False, (('tab', 1),)),
                                    ('default_yes', '@MENUS_YES', clean(mf.find(yes.block, 'action').block) if yes else list(CLICK),
                                     '@MENUS_USE_DEFAULT_SETTINGS', True, ())])
        new.append(cv.button('vision_resetpage', (284, fy, 150, 44), ref('Reset Page'), list(CLICK) + ['uiScript', 'resetPage', ';'],
                             18, 'plain', ref('Sets the settings of this page to their defaults. Revert brings them back.')))
        new.append(cv.item('vision_dot', (454, fy + 19, 6, 6), ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *ACCENT), ('radius', 3),
                           ('decoration',)))
        new.append(cv.text('vision_dot_text', (468, fy, 360, 44), ref('Changed from default, click the dot to reset'), 13, cv.MUTED,
                           'left', 0, FONT, ('decoration',)))
        # (the dot in the colour of the warning before the widget of a row, Item_Row_Paint; hidden while the warning of
        # the bar shows, which stands where it would)
        new.append(cv.item('vision_rdot', (836, fy + 19, 6, 6), ('style', 'WINDOW_STYLE_PANEL'), ('backcolor', *cv.WARN), ('radius', 3),
                           ('decoration',), ('cvarTest', 'v_setupChangesState'), ('hideCvar', [], ['"2"'])))
        new.append(cv.text('vision_rdot_text', (850, fy, 260, 44), ref('Takes effect after a restart'), 13, cv.MUTED, 'left', 0, FONT,
                           ('decoration',), ('cvarTest', 'v_setupChangesState'), ('hideCvar', [], ['"2"'])))
        # Revert and Apply, which the state of the changes shows and hides (changesCvar: v_setupChangesState 0 none,
        # 1 changed, 2 changed and a restart needed)
        apply_w = 210
        apply_x, revert_x = w - 48 - apply_w, w - 48 - apply_w - 14 - 120
        state = (('cvarTest', 'v_setupChangesState'),)
        new.append(cv.text('vision_restart', (revert_x - 320, fy, 300, 44), ref('Some changes apply after a restart'), 14, cv.WARN,
                           'right', 0, FONT, ('decoration',), *state, ('showCvar', [], ['"2"'])))
        new.append(cv.button('vision_revert', (revert_x, fy, 120, 44), ref('Revert'), list(CLICK) + ['uiScript', 'changesRevert', ';'],
                             15, 'outline', None, *state, ('hideCvar', [], ['"0"'])))
        yes = next((e for e in items(old) if name_of(e.block) == 'vidrestart_yes'), None)
        restart = clean(list(mf.find(yes.block, 'action').block)) if yes else CLICK + ['uiScript', 'updatevideosetup', ';']
        new.append(cv.button('vision_apply', (apply_x, fy, apply_w, 44), ref('Apply'), list(CLICK) + ['uiScript', 'changesApply', ';'], 15,
                             'primary', None, *state, ('showCvar', [], ['"1"'])))
        new.append(cv.button('vision_apply_restart', (apply_x, fy, apply_w, 44), ref('Apply and Restart'),
                             ['uiScript', 'changesApply', ';'] + restart, 15, 'primary', None, *state, ('showCvar', [], ['"2"'])))
        off = cv.button('vision_apply_off', (apply_x, fy, apply_w, 44), ref('Apply'), list(CLICK), 15, 'outline', None, *state,
                        ('showCvar', [], ['"0"']), ('decoration',))
        mf.put(off.block, 'forecolor', *cv.MUTED)
        new.append(off)
    else:
        new.append(cv.fill('vision_foot_sep', (136, fy + 9, 1, 26), cv.EDGE))
        new.append(cv.button('vision_defaults', (140, fy, 140, 44), '@MENUS_DEFAULTS', list(CLICK) + ['uiScript', 'keysDefaults', ';'],
                             18, 'plain', ref('Gives every action the keys it has in the defaults of the game. Other binds stay.')))
        new.append(cv.text('vision_hint', (w - 48 - 600, fy, 600, 44), ref('Keys are saved as soon as you set them'), 14,
                           cv.MUTED, 'right', 0, FONT, ('decoration',)))

    # the pages of their own that buttons among the rows open, after the tabs and the page of the defaults
    if setup:
        first = len(pages) + 1 + (1 if made else 0)
        # (two pages of their own follow: the last must stay under PAGE_SEARCH)
        assert first + 1 < PAGE_SEARCH, 'Setup has %d pages, page %d is the search' % (first + 1, PAGE_SEARCH)
        chat = next(n for n, (title, _, _) in enumerate(pages) if title == 'Chat & Social') + 1
        updates = next(n for n, (title, _, _) in enumerate(pages) if title == 'VisionJK') + 1
        L0 = Layout(ingame)
        music = cv.item('vision_music_list', (0, 0, 1, 1), ('type', 'ITEM_TYPE_LISTBOX'), ('style', 'WINDOW_STYLE_PANEL'),
                        ('elementwidth', 120), ('elementheight', 40), ('font', FONT), ('textscale', cv.scale(16)),
                        ('elementtype', 'LISTBOX_TEXT'), ('feeder', 'FEEDER_MUSICPLAYERS'), ('textalign', 3), ('textaligny', 10),
                        ('textalignx', 14), ('bordercolor', *cv.EDGE), ('outlinecolor', *(ACCENT[:3] + ['0.22'])),
                        ('forecolor', *TEXT), ('backcolor', *cv.FIELD), ('radius', 6))
        new += card_page(first, (list_x, list_y, list_w), None, ref('Players of My Music'),
                         [(ref('Click a player to tick it, or to take the tick away.'), False),
                          (ref('Only the songs of ticked players are shown to the others.'), True)],
                         (music, list_h - 260),
                         [('vision_music_back', '@MENUS_BACK', list(CLICK) + ['setpage', str(chat), ';'], '@MENUS_BACK', False, ())])
        new += card_page(first + 1, (list_x, list_y, 720), ref('Update Channel'), '@MENUS_WARNING',
                         [(ref('Development builds are early test versions.'), False),
                          (ref('They can crash, corrupt your configs or not work on some servers.'), False),
                          (ref('You can switch back to Stable at any time.'), True)],
                         None,
                         [('vision_channel_no', ref('Stay on Stable'), list(CLICK) + ['setpage', str(updates), ';'], ref('Keep the releases.'),
                           False, ()),
                          ('vision_channel_yes', ref('Switch to Development'),
                           list(CLICK) + ['setcvar', 'v_updateChannel', 'dev', ';', 'setpage', str(updates), ';'],
                           ref('Update to the development builds from now on.'), True, ())])
        marks = {PAGE_MARK % 'musicplayers': str(first), PAGE_MARK % 'updatechannel': str(first + 1)}
        for e in new:
            act = mf.find(e.block, 'action') if e.k == 'itemdef' else None
            if act and isinstance(act.block, list):
                act.block = [marks.get(w_, w_) for w_ in act.block]

    m[:] = [e for e in m if e.k != 'itemdef'] + new
    for key in ('onopen', 'onclose', 'onesc'):
        e = mf.find(m, key)
        if e and isinstance(e.block, list):
            e.block = no_video_warning(clean(e.block)) if key == 'onesc' and setup else clean(e.block)
    if setup:
        e = mf.find(m, 'onopen')
        if e and isinstance(e.block, list):
            e.block = ['uiScript', 'getsoundsetup', mf.NL] + e.block
    for key in ('descx', 'descy', 'descalignment', 'descscale'):
        mf.drop(m, key)
    if ingame:
        mf.put(m, 'canvas', cv.IN_W, cv.IN_H)
        mf.put(m, 'rect', 40, 75, w, cv.IN_H - 110)
        mf.put(m, 'style', 'WINDOW_STYLE_PANEL')
        mf.put(m, 'backcolor', *WINDOW)
        mf.put(m, 'bordercolor', *PANEL_EDGE)
        mf.put(m, 'radius', 12)
        mf.put(m, 'shadow', 30)
        for key in ('border', 'bordersize', 'background'):
            mf.drop(m, key)
    else:
        mf.put(m, 'canvas', cv.W, cv.H)
    mf.put(m, 'scrollRect', mf.fmt(list_x), mf.fmt(list_y), mf.fmt(list_w), mf.fmt(list_h))
    mf.put(m, 'scrollStep', cv.ROW)
    if folds:
        mf.put(m, 'foldCvar', 'v_setupFolds' if setup else 'v_controlsFolds')
    mf.put(m, 'searchCvar', search_cvar)
    if setup:
        mf.put(m, 'changesCvar', 'v_setupChanges')
