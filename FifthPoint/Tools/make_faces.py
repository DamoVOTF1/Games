"""Makes the faces that come up on the display when somebody is on the radio, into Content/Textures/Face_*.jpg. None of them is anybody: each is the
MakeHuman body shaped by the numbers in PEOPLE, with its photographed skin, and hair, clothes and helmets made here, photographed with Cycles.

    python Tools/make_faces.py                          all of them, five or six minutes each on two cores
    python Tools/make_faces.py AlphaOne                 only the ones whose names start like that
    python Tools/make_faces.py AlphaOne --draft         small and rough, to look at, into the working folder and not into the game
    python Tools/make_faces.py AlphaOne --rows=02 --looks=0     only some of the pictures, left in the working folder (FACES_WORK)
    python Tools/make_faces.py AlphaOne --join                  only put together and save again what is in the working folder
    python Tools/make_faces.py --makehuman=/some/where  where the MakeHuman things are (or set MAKEHUMAN)

Needs: pip install bpy scipy scikit-image numpy Pillow, and two sets of MakeHuman things unpacked anywhere under one folder (both CC0; only the finished
pictures go into the game, never these):
    the body and its shapes    https://github.com/makehumancommunity/makehuman      (makehuman/data/3dobjs/base.obj and makehuman/data/targets)
    skins, eyes, teeth         npm pack makehuman-data@0.0.2, then unpack it        (public/data/skins and public/data/proxies)

Each picture is 1536 by 1152: three rows of four, each 384 square, on pure black.
    across   mouth shut, half open, open, eyes shut. UI/PilotHUD.cpp picks one by how loud the voice is.
    down     facing us; just starting to look away (the eyes have nearly got there, the head has turned 6 degrees more); looking at something off screen
             (16 degrees more, and a little down). ROWS has the numbers. Everybody looks to the side they already face: see turn and side in PEOPLE.
The game fades from row to row, so the head is turned about the neck and keeps its size and height, hair, helmet and microphone go round with it, and the
shoulders are the same picture in all three. In a row only the first is taken whole; of the others only the part of the face that moves is taken again and laid
over the first, so nothing else can jump.

Sizes are in tenths of a metre. In MakeHuman Y is up and Z towards us; here X is to their left, Y away from us, Z up, and 0,0,0 is between the eyes.
"""
import json
import math
import os
import sys
import tempfile
import time

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from PIL import Image
from scipy import ndimage as ndi
from scipy.interpolate import splev, splprep
from scipy.spatial import cKDTree
from skimage import measure

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")
SIZE = 384
WORK = os.environ.get("FACES_WORK") or os.path.join(tempfile.gettempdir(), "faces_work", "parts")


def find(root):
    """the two folders called data, wherever they were unpacked"""
    body = skins = None
    for folder, inside, files in os.walk(root):
        if "base.obj" in files and os.path.exists(os.path.join(folder, "..", "targets", "nose", "nose-hump-incr.target")):
            body = os.path.dirname(folder)
        if "proxies" in inside and os.path.isdir(os.path.join(folder, "skins", "young_african_male", "textures")):
            skins = folder
    if not body or not skins:
        sys.exit(f"Did not find {'the MakeHuman body' if not body else 'the MakeHuman skins'} under {root}. The top of this file says where to get them.")
    return body, skins


ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
FLAGS = dict((a[2:].split("=", 1) + [""])[:2] for a in sys.argv[1:] if a.startswith("--"))
MH, NP = find(FLAGS.get("makehuman") or os.environ.get("MAKEHUMAN") or "/tmp/mh")

# What makes each of them themselves. face: MakeHuman shapes and how much of each (* is both sides); skin: photographs and how much of each; tone: what the
# skin ends up as; lid: how far the eyes are shut at rest; turn: of the head, in degrees, round (+ is to the right of the picture), down and over;
# frame: the top and bottom of the picture.
PEOPLE={
'LtCommanderOskker':dict(seed=11,sex='male',age_y=46,race={'caucasian':.75,'asian':.1,'african':.15},muscle=.6,weight=.5,age=.55,skin={'middleage_asian_male/textures/middleage_lightskinned_male_diffuse2.png':1},tone='ae7f5f',hair='17110e',lip='9a5f52',shadow=.75,blotch=1.,tired=.7,
  face={'nose/nose-hump-incr':.5,'nose/nose-scale-vert-incr':.25,'chin/chin-width-incr':.35,'chin/chin-prominent-incr':.25,'head/head-rectangular':.35,'*cheek/cheek-bones-incr':.4,'*cheek/cheek-inner-decr':.35,'eyebrows/eyebrows-trans-down':.3,'mouth/mouth-scale-horiz-incr':.25,'mouth/mouth-lowerlip-volume-decr':.3,'mouth/mouth-trans-in':.15,'nose/nose-trans-out':.08,'eyes/r-eye-trans-down':.12},
  rankz=-1.86,roomy=.14,frame=(1.27,-2.26),pan=.06,wears='uniform',suit='3a4336',trim='1c211b',rank='ltcdr',eye='brown',eye_gain=(.9,1.05,1.0),eye_sat=.75,lid=.05,lidasym=.03,turn=(-7,1,1.5),brow=dict(n=500,w=.8,col='17110e',len=.075,lift=1.),beard=dict(n=9000,len=.011,lie=.5,grey=.15),hairline=.012,style='swept',grey=.03,temples=.30),

'AlphaOne':dict(seed=23,sex='male',age_y=40,race={'caucasian':1.},muscle=.75,weight=.45,age=.55,skin={'middleage_caucasian_male/textures/middleage_lightskinned_male_diffuse.png':1},tone='c39a84',hair='4a2413',lip='a86c62',shadow=.35,blotch=1.9,flush=.7,tired=.8,freckles=.25,
  face={'nose/nose-curve-convex':.35,'nose/nose-scale-horiz-incr':.2,'nose/nose-point-width-incr':.3,'chin/chin-width-incr':.5,'chin/chin-cleft-incr':.5,'head/head-square':.55,'*cheek/cheek-bones-incr':.5,'*cheek/cheek-inner-decr':.45,'forehead/forehead-nubian-incr':.25,'mouth/mouth-upperlip-volume-decr':.5,'mouth/mouth-lowerlip-volume-decr':.25,'mouth/mouth-angles-down':.3,'nose/nose-trans-in':.15,'eyes/l-eye-trans-down':.12},
  rankz=-1.90,frame=(1.58,-2.32),pan=.0,wears='flightsuit',hat='helmet',keyz=3.4,suit='4b5148',mark='d2581a',rank='sergeant',eye='grey',eye_gain=(.50,.62,.76),eye_sat=.6,lid=.06,lidasym=-.03,turn=(6,1,-1.5),brow=dict(n=480,w=.95,col='4a2817',len=.07,arch=-.4),beard=dict(n=9500,len=.017,lie=.5,grey=.06,col='6a341c'),mood={'eyebrows-left-down':.25,'eyebrows-right-down':.35}),

'AlphaTwo':dict(seed=31,sex='male',age_y=26,race={'african':.9,'caucasian':.1},muscle=.65,weight=.5,age=.15,skin={'young_african_male/textures/young_darkskinned_male_diffuse.png':1},tone='704630',contrast=.85,hair='0c0908',lip='7a4a40',shadow=.45,blotch=.8,flush=.25,tired=.35,oil=.9,
  face={'nose/nose-scale-horiz-decr':.15,'nose/nose-hump-decr':.2,'head/head-oval':.4,'head/head-fat-decr':.2,'*cheek/cheek-bones-incr':.35,'chin/chin-prominent-incr':.3,'chin/chin-height-incr':.25,'mouth/mouth-scale-vert-decr':.15,'eyes/r-eye-trans-up':.1,'forehead/forehead-trans-backward':.2},
  frame=(1.56,-2.20),wears='flightsuit',hat='helmet',keyz=3.4,key=1.25,suit='4b5148',mark='1f6fc0',eye='brown',eye_gain=(.5,.55,.55),eye_sat=.7,lid=.05,lidasym=.02,turn=(-5,0,1.5),brow=dict(n=480,w=.85,col='0c0908',len=.055,arch=.6),beard=dict(n=2600,len=.008,lie=.6),pupil=.42),
'AlphaThree':dict(seed=47,sex='female',age_y=26,race={'caucasian':.9,'asian':.1},muscle=.4,weight=.45,age=.1,skin={'young_caucasian_female/textures/young_lightskinned_female_diffuse2.png':1},tone='d6a68e',hair='6b4d2a',lip='b8736a',shadow=0,blotch=1.3,flush=.7,tired=.45,freckles=.5,
  face={'mouth/mouth-lowerlip-volume-incr':.35,'mouth/mouth-scale-vert-incr':.15,'nose/nose-scale-horiz-decr':.3,'*eyes/eye-scale-incr':.15,'nose/nose-point-up':.3,'nose/nose-scale-vert-decr':.25,'nose/nose-width2-decr':.2,'head/head-diamond':.35,'*cheek/cheek-bones-incr':.5,'chin/chin-width-decr':.45,'chin/chin-triangle':.25,'mouth/mouth-upperlip-volume-incr':.25,'mouth/mouth-trans-in':.1,'eyes/l-eye-trans-up':.1,'*eyes/eye-trans-out':.15},
  mood={'eyebrows-left-inner-up':0.2,'eyebrows-right-inner-up':0.18},frame=(1.56,-2.20),wears='flightsuit',hat='helmet',keyz=3.4,key=.9,suit='4b5148',mark='d8ab22',eye='green',eye_gain=(.50,.56,.48),eye_sat=.75,lid=-.06,lidasym=.02,turn=(8,0,-2),brow=dict(n=360,w=.52,col='4a321b',len=.06,arch=1.2,lift=1.),lash='1c120c',lashlen=1.15,micside=1),
'SectorControl':dict(seed=53,sex='female',age_y=29,race={'caucasian':.5,'asian':.3,'african':.2},muscle=.5,weight=.45,age=.15,skin={'young_asian_female/textures/young_lightskinned_female_diffuse3.png':1},tone='b58262',hair='1c110b',lip='9c5a52',shadow=0,blotch=1.,flush=.5,tired=.5,
  face={'head/head-oval':.6,'nose/nose-scale-horiz-decr':.2,'nose/nose-curve-concave':.2,'mouth/mouth-lowerlip-volume-incr':.25,'mouth/mouth-scale-horiz-decr':.15,'chin/chin-width-decr':.5,'neck/neck-scale-horiz-decr':.35,'*eyes/eye-scale-incr':.2,'*cheek/cheek-volume-incr':.25,'eyes/r-eye-trans-down':.1,'nose/nose-trans-out':.06,'*eyes/eye-corner2-up':.3},
  lashlen=1.15,mood={'mouth-corner-puller':.10,'eyebrows-left-inner-up':0.3,'eyebrows-right-inner-up':0.27},frame=(1.42,-2.10),wears='uniform',hat='headset',suit='46586a',trim='2b3743',col0=(-1.94,-1.50),eye='brown',eye_gain=(.62,.7,.66),eye_sat=.8,lid=-.06,turn=(9,1,-2),brow=dict(n=420,w=.58,col='1a100b',len=.065,arch=1.5,lift=.8),style='tied',hairline=.027,hairh=.12,micside=-1,cups=.82),
'Warthog':dict(seed=61,sex='female',age_y=34,race={'african':.55,'caucasian':.35,'asian':.1},muscle=.4,weight=.5,age=.15,skin={'middleage_african_female/textures/middleage_darkskinned_female_diffuse.png':.4,'young_african_female/textures/young_darkskinned_female_diffuse.png':.6},tone='8a5a3e',contrast=.8,hair='0f0b09',lip='84433f',shadow=0,blotch=.9,flush=.35,tired=.7,oil=.9,lines=.2,
  face={'head/head-oval':.55,'nose/nose-point-down':.1,'mouth/mouth-scale-horiz-incr':.1,'chin/chin-width-decr':.75,'chin/chin-triangle':.2,'neck/neck-scale-horiz-decr':.5,'*eyes/eye-scale-incr':.35,'nose/nose-scale-horiz-decr':.3,'mouth/mouth-lowerlip-volume-incr':.4,'mouth/mouth-upperlip-volume-incr':.4,'nose/nose-width2-decr':.2,'*cheek/cheek-bones-incr':.5,'*cheek/cheek-inner-decr':.2,'eyes/l-eye-trans-down':.12,'*eyes/eye-corner2-up':.3,'eyebrows/eyebrows-trans-up':.4},
  lashlen=1.3,mood={'eyebrows-left-inner-up':.14,'eyebrows-right-inner-up':.10},frame=(1.56,-2.14),wears='deck',stand=True,hat='headset',key=1.2,suit='9c4716',eye='brown',eye_gain=(.5,.5,.5),eye_sat=.7,lid=-.04,lidasym=.03,turn=(-8,0,2),brow=dict(n=380,w=.48,col='0f0b09',len=.055,arch=1.9,lift=1.2),style='tied',hairline=.030,hairh=.10,curl=.22,bun=np.array([.0,1.35,1.00]),puff=(.0,1.30,1.16,.40),micside=1,cups=.85,cupcol='2c3134'),
'DeckControl':dict(seed=71,sex='male',age_y=62,race={'caucasian':1.},muscle=.6,weight=.82,age=.95,skin={'old_caucasian_male/textures/old_lightskinned_male_diffuse.png':.6,'middleage_caucasian_male/textures/middleage_lightskinned_male_diffuse.png':.4},tone='bd8c72',hair='6f6b66',lip='9c625a',shadow=.25,blotch=2.,flush=1.3,tired=1.,lines=1.05,
  face={'head/head-fat-incr':.35,'neck/neck-double-incr':.4,'nose/nose-volume-incr':.45,'nose/nose-scale-horiz-incr':.45,'nose/nose-point-width-incr':.5,'nose/nose-curve-convex':.2,'*eyes/eye-bag-incr':.6,'*ears/ear-scale-incr':.4,'chin/chin-width-incr':.4,'forehead/forehead-nubian-incr':.2,'eyes/r-eye-trans-down':.15,'mouth/mouth-trans-out':.12},
  frame=(1.46,-2.10),wears='deck',vest='b98d14',hat='headset',suit='26303a',eye='blue',eye_gain=(.45,.48,.50),eye_sat=.45,lid=.05,lidasym=.04,turn=(6,1,-1),brow=dict(n=420,w=1.05,col='77716a',len=.10,thick=1.2),beard=dict(n=15000,len=.13,lie=.55,grey=.55,col='4f4a45',thick=.0011),style='crop',cut=(.07,.17),nhair=30000,hairline=-.010,grey=.5,cups=1.18,cupcol='7d1d14',micside=-1),
'CaptainMarsh':dict(seed=83,sex='female',age_y=39,race={'caucasian':1.},muscle=.6,weight=.32,age=.3,skin={'middleage_caucasian_female/textures/middleage_lightskinned_female_diffuse.png':.65,'young_caucasian_female/textures/young_lightskinned_female_diffuse.png':.35},tone='cc9b82',hair='2e1a0e',lip='a8565a',shadow=0,blotch=1.2,flush=.6,tired=.8,lines=.48,brow_lines=.3,
  face={'head/head-oval':.35,'head/head-rectangular':.35,'chin/chin-width-decr':.35,'neck/neck-scale-horiz-decr':.35,'*eyes/eye-scale-incr':.12,'nose/nose-scale-vert-incr':.15,'mouth/mouth-cupidsbow-incr':.3,'nose/nose-scale-horiz-decr':.3,'nose/nose-hump-incr':.3,'nose/nose-width2-decr':.3,'*cheek/cheek-bones-incr':.8,'*cheek/cheek-inner-decr':.7,'mouth/mouth-upperlip-volume-decr':.2,'chin/chin-prominent-incr':.3,'eyes/l-eye-trans-up':.1,'mouth/mouth-scale-horiz-incr':.25},
  rankz=-1.87,mood={'mouth-corner-puller':.10,'eyebrows-left-inner-up':.10,'eyebrows-right-inner-up':.06},frame=(1.36,-2.30),wears='uniform',suit='141d2f',trim='070a12',back='05070b',rank='captain',eye='blue',eye_gain=(.42,.50,.56),eye_sat=.6,lid=-.02,lidasym=.02,turn=(-6,1,1),brow=dict(n=380,w=.56,col='3a2416',len=.06,arch=1.5,lift=1.),style='tied',hairline=.033,hairh=.17,bun=np.array([0,1.85,-.35]),grey=0,lashlen=1.05),
'FleetControl':dict(seed=97,sex='male',age_y=52,race={'asian':.95,'caucasian':.05},muscle=.5,weight=.5,age=.55,skin={'middleage_asian_male/textures/middleage_lightskinned_male_diffuse2.png':.6,'old_asian_male/textures/old_lightskinned_male_diffuse2.png':.4},tone='c0946f',hair='14110f',lip='9f675a',shadow=.18,blotch=1.,flush=.5,tired=.7,lines=.6,
  face={'head/head-round':.3,'head/head-scale-horiz-incr':.15,'*cheek/cheek-bones-incr':.45,'*cheek/cheek-volume-incr':.2,'nose/nose-scale-horiz-incr':.1,'nose/nose-flaring-incr':.2,'chin/chin-width-incr':.15,'mouth/mouth-scale-horiz-incr':.1,'mouth/mouth-upperlip-volume-decr':.2,'eyes/l-eye-trans-down':.1,'nose/nose-trans-in':.06},
  mood={'mouth-corner-puller':.08,'eyebrows-left-inner-up':0.2,'eyebrows-right-inner-up':0.18},frame=(1.42,-2.10),wears='uniform',suit='141d2f',trim='070a12',hat='headset',eye='brown',eye_gain=(.5,.55,.52),eye_sat=.7,lid=.0,lidasym=.025,turn=(-5,0,1),brow=dict(n=400,w=.8,col='17130f',len=.07,arch=-.2,lift=.8),style='crop',cut=(.05,.15),lift=.6,hairline=.010,grey=.10,temples=1.,cups=.85,micside=1),
'GammaOne':dict(seed=101,sex='female',age_y=35,race={'caucasian':.6,'asian':.2,'african':.2},muscle=.45,weight=.48,age=.2,skin={'middleage_african_female/textures/middleage_darkskinned_female_diffuse.png':.35,'young_asian_female/textures/young_lightskinned_female_diffuse3.png':.65},tone='a5704d',contrast=.85,hair='0d0908',lip='95504a',shadow=0,blotch=.9,flush=.35,tired=1.,oil=.9,lines=.25,
  face={'head/head-oval':.5,'nose/nose-hump-incr':.35,'nose/nose-scale-vert-incr':.2,'nose/nose-point-down':.25,'nose/nose-scale-horiz-decr':.15,'chin/chin-width-decr':.7,'chin/chin-triangle':.2,'chin/chin-prominent-incr':.15,'*cheek/cheek-bones-incr':.45,'*cheek/cheek-inner-decr':.2,'*eyes/eye-scale-incr':.45,'mouth/mouth-lowerlip-volume-incr':.45,'mouth/mouth-upperlip-volume-incr':.3,'mouth/mouth-cupidsbow-incr':.2,'mouth/mouth-scale-horiz-incr':.1,'eyes/r-eye-trans-up':.1,'*eyes/eye-bag-incr':.25},
  mood={'eyebrows-left-inner-up':.06,'mouth-corner-puller':.06},frame=(1.56,-2.20),wears='flightsuit',hat='helmet',keyz=3.4,key=1.08,suit='4b5148',mark='2f8a3c',eye='brown',eye_gain=(.45,.48,.48),eye_sat=.8,lid=.0,lidasym=-.03,turn=(-7,1,1.5),brow=dict(n=520,w=.72,col='0c0807',len=.062,arch=1.7,lift=1.1),lash='0a0706',lashlen=1.25,micside=1),
'DeltaOne':dict(seed=113,sex='male',age_y=41,race={'caucasian':1.},muscle=.7,weight=.55,age=.5,skin={'middleage_caucasian_male/textures/middleage_lightskinned_male_diffuse.png':.35,'young_caucasian_male/textures/young_lightskinned_male_diffuse2.png':.65},tone='d3a68f',hair='8a6a40',lip='b07a70',shadow=.10,blotch=1.5,flush=1.,tired=.8,lines=.5,moles=0,broken=.05,
  face={'head/head-rectangular':.25,'head/head-round':.35,'head/head-scale-horiz-incr':.2,'*cheek/cheek-volume-incr':.3,'nose/nose-width2-incr':.5,'nose/nose-point-width-incr':.2,'nose/nose-flaring-incr':.2,'chin/chin-height-incr':.35,'chin/chin-width-incr':.3,'*cheek/cheek-bones-incr':.6,'*cheek/cheek-inner-decr':.3,'forehead/forehead-trans-backward':.2,'*eyes/eye-scale-decr':.2,'mouth/mouth-scale-horiz-incr':.3,'mouth/mouth-upperlip-volume-decr':.35,'*eyes/eye-eyefold-down':.3,'eyes/r-eye-trans-down':.12},
  rankz=-1.90,frame=(1.58,-2.28),wears='flightsuit',hat='helmet',keyz=3.4,key=.95,suit='4b5148',mark='dfe2e2',paint='4d555b',eye='blue',eye_gain=(.85,1.0,1.1),eye_sat=.42,lid=.05,lidasym=.02,turn=(5,0,-1),brow=dict(n=430,w=.8,col='9a7748',len=.07,arch=-.2),beard=dict(n=15000,len=.032,lie=.5,grey=.04,col='bd965c'),micside=-1),
}
LOOKS=[(0,0),(.17,0),(.34,0),(0,1)]      # how far the mouth is open, how far the eyes are shut
# The rows: how much further round the head is than in the first one, how far down, how far over; then where the eyes look, from the camera: round and down; and
# how much the lids come down after them. Everybody looks to the side they are already turned to (side: +1 is the right of the picture), and the eyes go first.
ROWS=[((0,0,0),(0,0),0),((6,.8,.3),(25,6),.05),((16,2.5,.8),(32,10),.10)]

def turned(p,row):
    """the same person looking away: row 0 is at us"""
    (yaw,down,over),gaze,lid=ROWS[row]; s=p.get('side') or (1 if p.get('turn',(1,))[0]>0 else -1); t=p.get('turn',(0,0,0)); k=p.get('away',1.)
    return dict(p,turn=(t[0]+s*yaw*k,t[1]+down,t[2]+s*over),look=(s*gaze[0]*k,gaze[1]),lid=p.get('lid',.12)+lid)

def load_base():
    V=[];T=[];F=[];FT=[];g=None
    for l in open(MH+'/3dobjs/base.obj'):
        if l.startswith('v '): V.append([float(a) for a in l.split()[1:4]])
        elif l.startswith('vt '): T.append([float(a) for a in l.split()[1:3]])
        elif l.startswith('g '): g=l.split()[1]
        elif l.startswith('f ') and g=='body':
            p=[t.split('/') for t in l.split()[1:]]
            F.append([int(a[0])-1 for a in p]); FT.append([int(a[1])-1 for a in p])
    return np.array(V),np.array(T),F,FT
_t={}
def target(name):
    if name not in _t:
        i=[];d=[]
        for l in open(f'{MH}/targets/{name}.target'):
            p=l.split()
            if len(p)==4 and p[0][0]!='#': i.append(int(p[0])); d.append([float(a) for a in p[1:]])
        _t[name]=(np.array(i,int),np.array(d,float).reshape(-1,3))
    return _t[name]
def add(V,name,w):
    if abs(w)<1e-6: return
    i,d=target(name); V[i]+=w*d
def macro(V,sex,age,race,muscle=.5,weight=.5):
    """age in years (25..90), race dict"""
    old=min(max((age-25)/65,0),1); A={'young':1-old,'old':old}
    def tri(v,lo,mid,hi):
        return {lo:max(0,1-2*v),mid:1-abs(2*v-1),hi:max(0,2*v-1)}
    M=tri(muscle,'minmuscle','averagemuscle','maxmuscle'); W=tri(weight,'minweight','averageweight','maxweight')
    for a,wa in A.items():
        for r,wr in race.items(): add(V,f'macrodetails/{r}-{sex}-{a}',wa*wr)
        for m,wm in M.items():
            for w,ww in W.items(): add(V,f'macrodetails/universal-{sex}-{a}-{m}-{w}',wa*wm*ww)

U0,U1,VA,VB=.63,1.0,.14,.83     # the part of the skin texture that is the head
S=3200
HU,HV=int((U1-U0)*S),int((VB-VA)*S)
SYM=.483
def srgb(a): a=np.clip(a,0,1); return np.where(a<=.0031308,a*12.92,1.055*a**(1/2.4)-.055)
def lin(a): a=np.clip(a,0,1); return np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
def hexc(t): return lin(np.array([int(t[i:i+2],16)/255 for i in (0,2,4)]))
# grids: array [i,j] = v index , u index ; stored as image with x=u, y=-v
_vv,_uu=np.mgrid[0:HV,0:HU]; GU=U0+(_uu+.5)/S; GV=VB-(_vv+.5)/S; GA=np.abs(GV-SYM); GS=GV-SYM
def smooth(x,a,b): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def noise(rng,sig,sx=None):
    n=ndi.gaussian_filter(rng.standard_normal((HV,HU)).astype(np.float32),(sig,sx or sig),mode='wrap',truncate=3); return n/n.std()
def crop(path):
    a=np.asarray(Image.open(path).convert('RGB')).astype(np.float32)/255
    n=a.shape[0]; out=np.stack([ndi.map_coordinates(ndi.gaussian_filter(a[...,c],0.35),[(1-GV)*n-.5,GU*n-.5],order=3,mode='nearest') for c in range(3)],-1)
    return np.clip(out,0,1)
def line(pts,w):
    """a soft line through points (a,u): a = distance from the middle line"""
    from scipy.interpolate import splprep,splev
    p=np.array(pts,float); k=min(3,len(p)-1); tck,_=splprep([p[:,0],p[:,1]],s=0,k=k); q=np.stack(splev(np.linspace(0,1,120),tck),-1)
    return q
def groove(out,pts,w,d,side=0,rng=None,taper=True):
    q=line(pts,w); n=len(q)
    if rng is not None:
        q=q+ndi.gaussian_filter1d(rng.standard_normal((n,2)),8,axis=0)*.0016
    t=np.linspace(0,1,n); amp=np.sin(np.pi*np.clip(t,.02,.98))**.6 if taper else np.ones(n)
    for s in ((1,-1) if side==0 else (side,)):
        lo=q.min(0)-5*w; hi=q.max(0)+5*w
        vs=sorted([SYM+s*lo[0],SYM+s*hi[0]])
        i0=max(0,int((VB-vs[1])*S)); i1=min(HV,int((VB-vs[0])*S)+1); j0=max(0,int((lo[1]-U0)*S)); j1=min(HU,int((hi[1]-U0)*S)+1)
        P=np.stack([GS[i0:i1,j0:j1]*s,GU[i0:i1,j0:j1]],-1); d2,ix=cKDTree(q).query(P.reshape(-1,2)); d2=d2.reshape(P.shape[:2]); ix=ix.reshape(P.shape[:2])
        g=-np.exp(-(d2/w)**2)+.35*np.exp(-((d2-2.0*w)/(1.2*w))**2)
        out[i0:i1,j0:j1]+=d*amp[ix]*g
def save(name,a,mode='RGB'):
    Image.fromarray((np.clip(a,0,1)*255+.5).astype(np.uint8)).save(f'{WORK}/{name}.png'); return f'{WORK}/{name}.png'
def blob(a,u,ra,ru): return np.exp(-((GA-a)/ra)**2-((GU-u)/ru)**2)

def skin(name,p):
    """returns file names of colour, height (pores + fine lines), roughness; and the coarse height map in dm for moving the mesh"""
    rng=np.random.default_rng(p['seed']); age=p['age']
    C=sum(w*crop(NP+'/skins/'+f) for f,w in p['skin'].items()); C=lin(C)
    ref=(GA>.02)&(GA<.06)&(GU>.86)&(GU<.90); m=np.median(C[ref],axis=0); tone=hexc(p['tone'])
    scalp=smooth(lum(C)/lum(m[None])[0],.75,.45)*(smooth(GU,.80,.74)+(GA>.085)) ; scalp=np.clip(scalp,0,1)
    gain=tone/m; C=C*gain; 
    if p.get('contrast'): C=tone*(np.clip(C,1e-4,1)/tone)**p['contrast']
    face=smooth(GA,.13,.10)
    # uneven blood and pigment
    L=C.mean(-1,keepdims=True)
    red=noise(rng,26)*.5+noise(rng,9)*.35+noise(rng,3)*.25; pig=noise(rng,40)*.5+noise(rng,12)*.4+noise(rng,2.2)*.3
    k=p.get('blotch',1.)
    C=C*np.stack([1+.012*k*red,1-.040*k*red,1-.035*k*red],-1)*(1+.028*k*pig)[...,None]
    fl=p.get('flush',.5)
    R=blob(.05,.872,.022,.018)*.9+blob(0,.868,.014,.014)*1.1+blob(0,.94,.02,.012)*.5+blob(.137,.84,.02,.03)*1.0+blob(.010,.80,.03,.01)*.3
    R*=(1+.25*noise(rng,7)); C=C*np.stack([1+.05*fl*R,1-.20*fl*R,1-.17*fl*R],-1)
    # under the eyes
    D=blob(.032,.852,.018,.006)+.8*blob(.016,.846,.006,.008); t=p.get('tired',.5)
    C=C*np.stack([1-.16*t*D,1-.20*t*D,1-.13*t*D],-1)
    # broken veins
    vn=np.abs(noise(rng,5)); ve=np.exp(-(vn/.05)**2)*(blob(.045,.873,.018,.014)+blob(0,.872,.012,.012)); C=C*np.stack([1-.02*ve*age*k,1-.13*ve*age*k,1-.10*ve*age*k],-1)
    # freckles and marks
    fr=p.get('freckles',0)
    if fr:
        n=int(2600*fr); a=rng.normal(0,.045,n); u=rng.normal(.862,.022,n); im=np.zeros((HV,HU),np.float32); i=((VB-(SYM+a))*S).astype(int); j=((u-U0)*S).astype(int); ok=(i>0)&(i<HV)&(j>0)&(j<HU)
        im[i[ok],j[ok]]=rng.uniform(.2,1,ok.sum())**2; f=ndi.gaussian_filter(im,1.5)*14+ndi.gaussian_filter(im*(im>.5),2.6)*22; f=np.clip(f,0,1)*min(1,.5+fr*.3)
        C=C*np.stack([1-.22*f,1-.38*f,1-.46*f],-1)
    for _ in range(p.get('moles',4)):
        a,u=rng.uniform(-.075,.075),rng.choice([rng.uniform(.77,.80),rng.uniform(.865,.95)]); r=rng.uniform(.0006,.0013)
        if abs(a)<.022 and .86<u<.925: continue
        g=np.exp(-(((GS-a)**2+(GU-u)**2)/r**2)); C=C*(1-g[...,None]*np.array([.45,.6,.65])*rng.uniform(.5,1))
    # stubble shows through the skin
    b=beardmap(); sh=p.get('shadow',0)
    if sh:
        dots=ndi.gaussian_filter((rng.random((HV,HU))<.05).astype(np.float32),.7)*6; s=b*sh*(.55+.6*np.clip(dots,0,1.2)); col=hexc(p['hair'])*.6+np.array([.02,.025,.035])
        C=C*(1-s[...,None]*.45)+col*s[...,None]*.16
    if p.get('style') and p.get('hat')!='helmet':
        d=np.clip(hairmap(p)*1.15,0,1)*.80; C=C*(1-d[...,None])+hexc(p['hair'])*.55*d[...,None]
    lips=lipmap()
    if 'lip' in p: lc=hexc(p['lip']); ll=C[lips>.8].mean(0); C=C*(1-lips[...,None])+lips[...,None]*(C*(lc/ll))
    C=C*(1-.18*lips*np.clip(noise(rng,7,1.2),0,2)*.5)[...,None]
    # ---- height
    pore=np.zeros((HV,HU),np.float32); 
    n1=noise(rng,1.15); n2=noise(rng,2.0); pits=-np.clip(n1-.9,0,2)*.8-np.clip(n2-1.0,0,2)*1.1
    zone=.35+.9*blob(0,.868,.022,.02)+.8*blob(.03,.868,.02,.02)+.35*blob(0,.795,.05,.02)+.4*blob(0,.945,.03,.015)
    fine=noise(rng,2.0,.7)*.22+noise(rng,.7,2.0)*.20+noise(rng,4)*.25
    H=(pits*zone*(.7+.5*age)+fine*.55)*(1-.75*lips)*face
    H+=lips*noise(rng,1.3,9)*-.45
    C=C*(1+np.clip(pits*zone,-2,0)*.045*(1-lips)*face)[...,None]
    W=np.zeros((HV,HU),np.float32)      # wrinkles, in units of their depth
    w=p.get('lines',age)
    wr=lambda pts,wd,d,sd=0: groove(W,pts,wd,d,sd,rng)
    for k2,u in enumerate((.772,.7835,.794,.8035)):
        wr([(-.055,u+.008),(-.03,u+rng.uniform(-.001,.001)),(0,u+.002),(.03,u+rng.uniform(-.001,.001)),(.055,u+.008)],.0011,w*p.get('brow_lines',1)*(.35,.8,1,.55)[k2]*rng.uniform(.7,1.1),1)
    for sd in (1,-1):
        wr([(.0065,.832),(.0055,.823),(.0075,.812)],.0011,.8*w*rng.uniform(.6,1.2),sd)
        for d in (-.010,-.0045,.0015,.007,.012): wr([(.0535,.838+d*.3),(.064,.839+d*1.1),(.076,.842+d*2.2)],.0008,.8*w*rng.uniform(.3,1),sd)
        wr([(.016,.845),(.027,.8525),(.040,.852),(.050,.846)],.0013,.9*w*rng.uniform(.8,1.1),sd)
        wr([(.014,.849),(.024,.8585),(.038,.8605)],.0016,.55*w,sd)
        wr([(.0195,.866),(.0265,.880),(.0315,.895),(.034,.908)],.0034,(.12+.62*w)*rng.uniform(.85,1.15),sd); wr([(.020,.867),(.0265,.880),(.031,.893)],.0011,.55*max(0,w-.3),sd)
        wr([(.0285,.9135),(.031,.923),(.0315,.934)],.0024,(.05+.5*w)*rng.uniform(.8,1.2),sd)
        for d in range(5): x=.002+.0045*d+rng.uniform(-.001,.001); wr([(x,.8925),(x*1.05,.897)],.0006,.35*max(0,w-.5),sd)
        for d in range(3): wr([(.045+.007*d,.875),(.049+.008*d,.893),(.050+.008*d,.91)],.0009,.5*max(0,w-.45)*rng.uniform(.4,1),sd)
    wr([(-.02,.9325),(0,.9305),(.02,.9325)],.0014,.5*w,1)
    for u in (.972,.985): wr([(-.07,u-.02),(0,u),(.07,u-.02)],.0012,.9*w,1)
    C=C*(1+np.clip(W,-1.5,0)*.10)[...,None]*np.stack([np.ones_like(W),1+np.clip(W,-1.5,0)*.03,1+np.clip(W,-1.5,0)*.03],-1)
    cr=noise(rng,1.0,3.2)*noise(rng,6)*.16*w*w*(blob(.045,.855,.03,.02)+blob(0,.97,.09,.03)); H+=cr
    h=np.clip(.5+(H*.10+np.clip(W,-2,1)*.16),0,1)
    oil=blob(0,.865,.014,.02)+.7*blob(0,.79,.045,.018)+.5*blob(.03,.862,.015,.01)+.4*blob(0,.945,.02,.01)
    r=.56-.13*oil*p.get('oil',1)+.035*noise(rng,2)+.03*noise(rng,10)-.16*lips+.05*age
    return dict(col=save(name+'_col',srgb(C)),hgt=save(name+'_hgt',h),rgh=save(name+'_rgh',np.clip(r,.2,.9))),W
def lum(c): return c@np.array([.25,.6,.15])
_m={}
def hairmap(p):
    if 'f' not in _m:
        for s_,f in (('f','young_african_female/textures/young_darkskinned_female_diffuse.png'),('m','young_african_male/textures/young_darkskinned_male_diffuse.png')):
            c=crop(NP+'/skins/'+f); l=lum(c); m=np.median(l[(GA>.02)&(GA<.06)&(GU>.86)&(GU<.90)]); d=smooth(ndi.gaussian_filter(l,3)/m,.62,.30); d*=(smooth(GU,.80,.785)+smooth(GA,.095,.11)>.5); _m[s_]=d
    M=_m['f' if p['sex']=='female' else 'm']; sh=p.get('hairline',0); w=np.clip(smooth(GA,.13,.09),0,1); r=np.random.default_rng(p['seed']+5)
    wob=ndi.gaussian_filter(r.standard_normal((HV,HU)),25); wob=wob/wob.std()*.0016
    M=ndi.map_coordinates(M,[_vv,_uu-(sh*w+wob)*S],order=1,mode='nearest')
    return ndi.gaussian_filter(M,13) if p.get('style')=='tied' else M      # thins out at the edge instead of stopping
def beardmap():
    if 'b' not in _m:
        # lower jaw, chin, lip; sideburn
        top=np.interp(GA,[0,.018,.030,.045,.060,.080,.100,.115,.13],[.882,.882,.893,.907,.905,.893,.870,.84,.83])
        bot=np.interp(GA,[0,.03,.06,.09,.115],[.965,.962,.948,.925,.90])
        b=smooth(GU,top-.003,top+.008)*smooth(GU,bot+.014,bot-.008)*smooth(GA,.126,.112)
        b*=1-np.exp(-((GA/.010)**2+((GU-.9285)/.0035)**2))*.35; b*=1-lipmap(.0022)
        b*=1-.5*np.exp(-((GA-.017)/.007)**2-((GU-.9275)/.006)**2)
        _m['b']=ndi.gaussian_filter(b,3)
    return _m['b']
def lipmap(grow=0):
    a=np.array([0,.006,.012,.018,.022,.0235]); top=np.interp(GA,a,[.8985,.8968,.8985,.903,.908,.911])-grow; bot=np.interp(GA,a,[.9215,.9212,.9195,.916,.9125,.911])+grow
    return ndi.gaussian_filter((smooth(GU,top-.0008,top+.0008)*smooth(GU,bot+.0009,bot-.0009)*smooth(GA,.0248,.0228)),1.5)

V0,T,F,FT=load_base()
TA=T
UVOF={}
for f,t in zip(F,FT):
    for a,b in zip(f,t): UVOF.setdefault(a,T[b])
UVAT=np.array([UVOF.get(i,(0,0)) for i in range(13380)])
def B(P): P=np.asarray(P,float); return np.stack([P[...,0],-P[...,2],P[...,1]],-1)
LIDU=[6847,6844,6841,6838,6785,6784,6790,6793,6796,6799,6802,6805]; LIDL=[6837,6834,6831,6828,6825,6820,6817,6814]
_body=V0[:13380]; _kd=cKDTree(_body)
MIR=_kd.query(_body*[-1,1,1])[1]

def shape(p,mouth,shut):
    V=V0.copy(); macro(V,p['sex'],p['age_y'],p['race'],p.get('muscle',.5),p.get('weight',.5))
    for k,w in p['face'].items():
        if k.startswith('*'): add(V,k[1:].replace('/','/l-',1),w); add(V,k[1:].replace('/','/r-',1),w)
        else: add(V,k,w)
    eye=.5*(V[14598:14668].mean(0)+V[14670:14740].mean(0))
    U='expression/units/caucasian/'
    lid=p.get('lid',.12)
    o=p.get('open',1.)
    add(V,U+'mouth-open',mouth*o)
    add(V,U+'mouth-corner-puller',.5*mouth*o); add(V,U+'mouth-retraction',.35*mouth*o)
    # the corners would drop with the jaw, which looks worried: hold them where they are, a little firm
    a,u=np.abs(UVAT[:,1]-SYM),UVAT[:,0]; w=np.exp(-((a-.0235)/.0105)**2-((u-.910)/.0075)**2)*(u>0); V[:13380,1]+=w*mouth*p.get('firm',.045)
    if p.get('broken'):      # a nose that was broken once: the bridge goes to one side and the tip comes back
        t=np.clip((u-.836)/(.883-.836),0,1); V[:13380,0]+=p['broken']*np.exp(-(a/.014)**2)*(u>.83)*(u<.89)*(np.sin(np.pi*t**.8)*1.-.35*np.sin(np.pi*t**2.5)); V[:13380,2]+=abs(p['broken'])*.9*np.exp(-(a/.010)**2)*np.exp(-((u-.851)/.0055)**2)
    a=p.get('lidasym',.03)
    add(V,U+'eye-left-closure',lid+a+(1-lid-a)*shut); add(V,U+'eye-right-closure',lid-a+(1-lid+a)*shut)
    for k,w in p.get('mood',{}).items(): add(V,U+k,w)
    return B(V-eye)
def pose(P,p):
    """turn the head on the neck"""
    yaw,pitch,roll=[math.radians(a) for a in p.get('turn',(0,0,0))]
    # all of the skull and the jaw goes round together; the twist is in the neck, from under the chin and the back of the skull down to the collar
    w=smooth(P[...,2]-.29*(P[...,1]+.2),-2.05,-1.25)[...,None]; c=np.array([0,.75,-1.1]); Q=P-c
    for ax,an in ((2,yaw),(0,pitch),(1,roll)):
        an=an*w[...,0]; i,j=[(1,2),(2,0),(0,1)][ax]; a,b=Q[...,i].copy(),Q[...,j].copy(); Q[...,i]=a*np.cos(an)-b*np.sin(an); Q[...,j]=a*np.sin(an)+b*np.cos(an)
    return Q+c
def link(o): bpy.context.scene.collection.objects.link(o); return o
def mesh(name,P,F,uv=None,mat=None,smooth_=True):
    m=bpy.data.meshes.new(name); m.from_pydata(np.asarray(P).tolist(),[],[list(map(int,f)) for f in F])
    if uv is not None: l=m.uv_layers.new(name='uv'); l.data.foreach_set('uv',np.asarray(uv,np.float32).ravel())
    if smooth_: m.shade_smooth()
    if mat: m.materials.append(mat)
    return link(bpy.data.objects.new(name,m))
class Surf:
    rest=still=None      # the face as it is at rest in the first row, and in this one
    """a mesh after subdivision, as plain arrays, that hair can be planted on"""
    def __init__(s,o):
        e=o.evaluated_get(bpy.context.evaluated_depsgraph_get()); m=e.to_mesh(); n=len(m.vertices)
        s.v=np.empty(n*3,np.float32); m.vertices.foreach_get('co',s.v); s.v=s.v.reshape(-1,3).astype(float)
        s.n=np.empty(n*3,np.float32); m.vertex_normals.foreach_get('vector',s.n); s.n=s.n.reshape(-1,3).astype(float)
        m.calc_loop_triangles(); k=len(m.loop_triangles); t=np.empty(k*3,np.int32); m.loop_triangles.foreach_get('vertices',t); s.t=t.reshape(-1,3)
        l=np.empty(k*3,np.int32); m.loop_triangles.foreach_get('loops',l); uv=np.empty(len(m.loops)*2,np.float32); m.uv_layers[0].data.foreach_get('uv',uv); s.uv=uv.reshape(-1,2)[l].reshape(-1,3,2).astype(float)
        e.to_mesh_clear()
    def sample(s,rng,n,dens):
        if s.rest: return s.rest.sample(rng,n,dens)      # hair grows in the same places whatever the face is doing
        c=s.uv.mean(1); a=s.v[s.t]; ar=np.linalg.norm(np.cross(a[:,1]-a[:,0],a[:,2]-a[:,0]),axis=1)*dens(c[:,0],c[:,1],a.mean(1),s.n[s.t].mean(1)); cu=np.cumsum(ar)
        i=np.searchsorted(cu,rng.random(n)*cu[-1]); r=rng.random((n,2)); f=r.sum(1)>1; r[f]=1-r[f]
        return i,np.stack([1-r.sum(1),r[:,0],r[:,1]],-1)
    def at(s,ib):
        i,b=ib; b=b[...,None]; p=(s.v[s.t[i]]*b).sum(1); n=(s.n[s.t[i]]*b).sum(1); n/=np.linalg.norm(n,axis=1)[:,None]
        e1=s.v[s.t[i,1]]-s.v[s.t[i,0]]; e2=s.v[s.t[i,2]]-s.v[s.t[i,0]]; d1=s.uv[i,1]-s.uv[i,0]; d2=s.uv[i,2]-s.uv[i,0]; det=(d1[:,0]*d2[:,1]-d1[:,1]*d2[:,0]); det=np.where(abs(det)<1e-12,1e-12,det)[:,None]
        tu=(e1*d2[:,1:]-e2*d1[:,1:])/det; tv=(e2*d1[:,:1]-e1*d2[:,:1])/det
        uv=(s.uv[i]*b).sum(1); N=lambda a:a/np.maximum(np.linalg.norm(a,axis=1)[:,None],1e-9)
        return p,n,N(tu),N(tv),uv
# ------------------------------------------------ materials
class Mat:
    def __init__(s,name):
        s.m=bpy.data.materials.new(name); s.m.use_nodes=True; s.t=s.m.node_tree; s.t.nodes.clear(); s.out=s.n('OutputMaterial')
    def n(s,kind,**kw):
        n=s.t.nodes.new('ShaderNode'+kind)
        for k,v in kw.items():
            if k[0]=='_': n.inputs[k[1:].replace('_',' ')].default_value=v
            else: setattr(n,k,v)
        return n
    def l(s,a,b): s.t.links.new(a,b)
    def principled(s,**kw):
        b=s.n('BsdfPrincipled',subsurface_method='RANDOM_WALK_SKIN')
        for k,v in kw.items(): b.inputs[k.replace('_',' ')].default_value=(*v,1) if k in('Base_Color','Sheen_Tint','Coat_Tint','Specular_Tint','Emission_Color') else v
        s.l(b.outputs[0],s.out.inputs[0]); return b
    def img(s,f,data=False,vec=None,ext='EXTEND'):
        n=s.n('TexImage',interpolation='Cubic',extension=ext); n.image=bpy.data.images.load(f,check_existing=False); 
        if data: n.image.colorspace_settings.name='Non-Color'
        if vec: s.l(vec,n.inputs[0])
        return n
def skinmat(name,maps,p):
    M=Mat(name); uv=M.n('UVMap'); mp=M.n('Mapping'); mp.inputs[1].default_value=(-U0/(U1-U0),-VA/(VB-VA),0); mp.inputs[3].default_value=(1/(U1-U0),1/(VB-VA),1); M.l(uv.outputs[0],mp.inputs[0])
    b=M.principled(Subsurface_Weight=1.0,Subsurface_Radius=(1,.36,.19),Subsurface_Scale=.034*p.get('sss',1),Subsurface_IOR=1.4,Subsurface_Anisotropy=.7,IOR=1.42,Coat_Weight=.10*p.get('oil',1),Coat_Roughness=.28)
    c=M.img(maps['col'],vec=mp.outputs[0]); M.l(c.outputs[0],b.inputs['Base Color']); r=M.img(maps['rgh'],True,mp.outputs[0]); M.l(r.outputs[0],b.inputs['Roughness'])
    h=M.img(maps['hgt'],True,mp.outputs[0]); bu=M.n('Bump',_Strength=p.get('bump',.5),_Distance=.045); M.l(h.outputs[0],bu.inputs['Height']); M.l(bu.outputs[0],b.inputs['Normal'])
    return M.m
def hairmat(name,col,rough=.32,rad=.4,coat=0.,vary=.35,emel=None):
    M=Mat(name); h=M.n('BsdfHairPrincipled'); h.parametrization='COLOR'; h.inputs['Color'].default_value=(*col,1); h.inputs['Roughness'].default_value=rough; h.inputs['Radial Roughness'].default_value=rad; h.inputs['Coat'].default_value=coat
    i=M.n('HairInfo'); mx=M.n('MapRange',_To_Min=1-vary,_To_Max=1+vary); M.l(i.outputs['Random'],mx.inputs[0]); v=M.n('HueSaturation'); v.inputs['Color'].default_value=(*col,1); M.l(mx.outputs[0],v.inputs['Value']); M.l(v.outputs[0],h.inputs['Color'])
    for k in ('Random Roughness',): h.inputs[k].default_value=.3
    M.l(h.outputs[0],M.out.inputs[0]); return M.m
def strands(name,P,r0,r1,mat,pw=1.):
    """P: n strands x k points x 3"""
    n,k=P.shape[:2]; c=bpy.data.hair_curves.new(name); c.add_curves([k]*n); c.attributes['position'].data.foreach_set('vector',P.astype(np.float32).ravel())
    t=np.linspace(0,1,k)**pw; r=np.broadcast_to(np.asarray(r0)[...,None] if np.ndim(r0) else r0,(n,1))*(1-t)+r1*t
    a=c.attributes.get('radius') or c.attributes.new('radius','FLOAT','POINT'); a.data.foreach_set('value',r.astype(np.float32).ravel())
    c.materials.append(mat); return link(bpy.data.objects.new(name,c))
def unit(a): return a/np.maximum(np.linalg.norm(a,axis=-1,keepdims=True),1e-9)
# ------------------------------------------------ parts
def grow(surf,roots,rng,length,field,k=10,lift=.4,stiff=.5,rough=.25,clump=40,pull=.5,offs=None,curl=0.,gap=.004):
    """strands that start at the roots, go the way field(p,n) says and lie on the head. length: one per strand"""
    p,n,tu,tv,uv=surf.at(roots); N=len(p); kd=cKDTree(surf.v); step=(length/(k-1))[:,None]
    nc=max(1,N//clump); cen=p[rng.choice(N,nc,replace=False)]; dist,cid=cKDTree(cen).query(p)
    jc=rng.normal(0,rough,(nc,3))[cid]; js=rng.normal(0,rough*.45,(N,3)); off=np.zeros(N) if offs is None else offs
    d=unit(unit(field(p,n)+jc+js)+n*lift); P=[p]; q=p.copy()
    ph=rng.uniform(0,6.28,(nc,3))[cid]+rng.normal(0,.5,(N,3))
    for i in range(1,k):
        t=i/(k-1); _,ix=kd.query(q); sn=surf.n[ix]; sp=surf.v[ix]; h=((q-sp)*sn).sum(1)
        g=field(q,sn)+jc+js; g=unit(g-(g*sn).sum(1)[:,None]*sn)
        up=np.clip((off*min(1,t*3)+gap-h)/np.maximum(step[:,0],1e-6),-.45,1.2)[:,None]*sn
        d=unit(d*stiff+(g+up)*(1-stiff)); w=curl*np.sin(ph+t*7) if curl else 0
        q=q+(d+w)*step; _,ix=kd.query(q); h=((q-surf.v[ix])*surf.n[ix]).sum(1); q=q+np.maximum(gap-h,0)[:,None]*surf.n[ix]; P.append(q)
    P=np.stack(P,1)
    # strands of a lock come together towards their tips
    lead=np.zeros(nc,int); order=np.argsort(-dist); lead[cid[order]]=order; L=P[lead[cid]]; t=np.linspace(0,1,k)[None,:,None]**1.5
    return P+(L-P)*t*pull*np.exp(-(dist[:,None,None]/.25)**2)
def scalp_density(p):
    M=hairmap(p)
    def f(u,v,P,n):
        j=np.clip(((u-U0)*S).astype(int),0,HU-1); i=np.clip(((VB-v)*S).astype(int),0,HV-1); ok=(u>U0)&(v>VA)&(v<VB)
        return np.where(ok,M[i,j],1.*(u<=U0)*(u>.5))*(P[:,2]>-1.25)
    return f
def eyes(p,P):
    """two eyeballs: white and iris with a clear dome over them. P: where the base points ended up"""
    f=Image.open(f"{NP}/proxies/eyes/HighPolyEyes/textures/{p['eye']}_eye.png").convert('RGB'); a=np.asarray(f).astype(float)/255
    iris=a[360-60:360+60,150-60:150+60]; n=256; yy,xx=np.mgrid[0:n,0:n]; r=np.hypot(xx-n/2+.5,yy-n/2+.5)/(n/2)
    im=np.stack([ndi.map_coordinates(iris[...,c],[yy*119/255,xx*119/255],order=3) for c in range(3)],-1); im=lin(im)
    g=im.mean(-1,keepdims=True); im=g+(im-g)*p.get('eye_sat',1.); im=im*np.array(p.get('eye_gain',(1,1,1)))*1.15
    im*=(1-.85*smooth(r,.80,.97))[...,None]*(.75+.5*smooth(r,.35,.7))[...,None]; im[r<p.get('pupil',.36)]=.0015
    ifile=save('iris_'+p['name'],srgb(im)); wf=a[20:490,5:300]
    M=Mat('iris'); uv=M.n('UVMap'); t=M.img(ifile,vec=uv.outputs[0]); b=M.principled(Roughness=.6,IOR=1.2); M.l(t.outputs[0],b.inputs['Base Color'])
    W=Mat('white'); c=W.n('TexCoord'); nz=W.n('TexNoise',_Scale=9.,_Detail=4.); W.l(c.outputs['Object'],nz.inputs[0]); rv=W.n('TexNoise',noise_type='RIDGED_MULTIFRACTAL',_Scale=11.,_Detail=5.); W.l(c.outputs['Object'],rv.inputs[0])
    g_=W.n('NewGeometry'); at=W.n('Attribute',attribute_name='edge'); ramp=W.n('ValToRGB'); e=ramp.color_ramp.elements; e[0].position=.0; e[0].color=(.055,.05,.05,1); e[1].position=.14; e[1].color=(.66,.60,.56,1); x=e.new(.5); x.color=(.60,.51,.46,1); x=e.new(1.); x.color=(.50,.30,.25,1)
    W.l(at.outputs['Fac'],ramp.inputs[0]); mx=W.n('Mix',data_type='RGBA',blend_type='MULTIPLY'); mx.inputs[0].default_value=.8; W.l(ramp.outputs[0],mx.inputs[6]); r2=W.n('ValToRGB'); r2.color_ramp.elements[0].position=.55; r2.color_ramp.elements[0].color=(1,1,1,1); r2.color_ramp.elements[1].position=.95; r2.color_ramp.elements[1].color=(.8,.38,.32,1); W.l(rv.outputs[0],r2.inputs[0]); W.l(r2.outputs[0],mx.inputs[7])
    b=W.principled(Subsurface_Weight=.5,Subsurface_Radius=(1,.5,.35),Subsurface_Scale=.01,Roughness=.25); W.l(mx.outputs[2],b.inputs['Base Color'])
    G=Mat('cornea'); tr=G.n('BsdfTransparent'); gl=G.n('BsdfGlossy',_Roughness=.03); fr=G.n('Fresnel',_IOR=1.376); mi=G.n('MixShader'); G.l(fr.outputs[0],mi.inputs[0]); G.l(tr.outputs[0],mi.inputs[1]); G.l(gl.outputs[0],mi.inputs[2]); G.l(mi.outputs[0],G.out.inputs[0])
    gx,gy=p.get('gaze',(0,0)); out=[]
    for s,(i0,i1) in ((1,(14598,14668)),(-1,(14670,14740))):
        H=P[i0:i1]; c=H.mean(0); R=p.get('ball',.148)*.985
        # look at the camera
        cam_=np.array([gx,-14.,gy]); f_=unit(cam_-c)
        if p.get('look',(0,0))!=(0,0): ya,do=[math.radians(a) for a in p['look']]; f_=unit(np.array([math.sin(ya)*math.cos(do),-math.cos(ya)*math.cos(do),-math.sin(do)])*12-c)
        f_=unit(f_+np.array([-.004*s,0,0])); rt=unit(np.cross(f_,[0,0,1.])); up=np.cross(rt,f_)
        ri=.0615*R/.146; th0=math.asin(ri/R)
        def rev(prof,m=64):
            a_=np.linspace(0,2*np.pi,m,endpoint=False); X=[];
            for rr,zz in prof: X.append(c+(np.cos(a_)[:,None]*rt+np.sin(a_)[:,None]*up)*rr+f_*zz)
            X=np.concatenate(X); Fq=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j) for i in range(len(prof)-1) for j in range(m)]; return X,Fq
        ths=np.concatenate([np.linspace(th0*.97,th0*1.6,8),np.linspace(th0*1.7,2.6,22)]); prof=[(R*math.sin(t),R*math.cos(t)) for t in ths]
        X,Fq=rev(prof); o=mesh('white',X,Fq,mat=W.m); ed=np.repeat((ths-ths[0])/1.0,64).clip(0,1); o.data.attributes.new('edge','FLOAT','POINT').data.foreach_set('value',ed.astype(np.float32))
        zi=R*math.cos(th0); prof=[(ri*q,zi-.012*(1-q)**1.0-.002) for q in (1.02,.85,.7,.5,.36,.2,.001)]; X,Fq=rev(prof); m_=64
        q=(X-c); uv=np.stack([.5+(q@rt)/ri*.5,.5+(q@up)/ri*.5],-1); mesh('iris',X,Fq,uv=uv[np.array(Fq).ravel()],mat=M.m)
        # clear dome
        bul=.026; prof=[]
        for t in np.linspace(.001,1.25,40):
            rr=R*1.003*math.sin(t); zz=R*1.003*math.cos(t); q=rr/(ri*1.12); zz+=bul*max(0,1-q*q)**1.25 if q<1 else 0; prof.append((rr,zz))
        X,Fq=rev(prof); o=mesh('cornea',X,Fq,mat=G.m); o.visible_shadow=False
        out.append((c,R,f_))
    return out
def lidline(P,ids,s,k=40):
    i=ids if s>0 else [MIR[a] for a in ids]; t,_=splprep(P[i].T,s=0); return np.stack(splev(np.linspace(0,1,k),t),-1)
def lashes(p,P,surf,rng,balls):
    M=hairmat('lash',hexc(p.get('lash','140e0b')),.3,.4); kd=cKDTree(surf.v); fem=p['sex']=='female'
    for s in (1,-1):
        c,R,f_=balls[0 if s>0 else 1]
        for ids,n,ln,up in ((LIDU,110 if fem else 85,(.085 if fem else .062)*p.get('lashlen',1),1),(LIDL,48,.030,-1)):
            q=lidline(P,ids,s,200); t=np.sort(rng.uniform(.03,1,n)); i=(t*199).astype(int); r=q[i]; _,ix=kd.query(r); r=surf.v[ix]*.5+r*.5; out=unit(r-c); 
            side=unit(np.cross([0,0,1.],out)); L=ln*(.55+.55*np.sin(np.pi*np.clip(t*.85+.12,0,1)))*rng.uniform(.6,1.1,n); fan=(t-.45)*1.1*s
            d0=unit(out*1.0+np.array([0,0,-.25*up])+side*fan[:,None]+rng.normal(0,.13,(n,3))); d1=unit(out*.55+np.array([0,0,1.0*up])+side*fan[:,None]*1.1+rng.normal(0,.13,(n,3)))
            pts=[r+out*.002]; 
            for k_ in range(1,7): w=k_/6; pts.append(pts[-1]+unit(d0*(1-w)+d1*w)*(L/6)[:,None])
            strands('lash',np.stack(pts,1),.0019 if up>0 else .0011,.0004,M)
        # wet edge where the lower lid meets the eye
    W=Mat('wet'); b=W.n('BsdfGlass',_Roughness=.05,_IOR=1.33); tr=W.n('BsdfTransparent'); gl=W.n('BsdfGlossy',_Roughness=.06); mi=W.n('MixShader'); mi.inputs[0].default_value=.12; W.l(tr.outputs[0],mi.inputs[1]); W.l(gl.outputs[0],mi.inputs[2]); W.l(mi.outputs[0],W.out.inputs[0])
    for s in (1,-1):
        c,R,f_=balls[0 if s>0 else 1]; q=lidline(P,LIDL,s,40); d=unit(q-c); r=c+d*np.minimum(np.linalg.norm(q-c,axis=1),R+.006)[:,None]+np.array([0,0,.003])
        o=strands('wet',r[None],.0045,.0045,W.m); o.visible_shadow=False
def brows(p,surf,rng):
    b=p.get('brow',{}); n=b.get('n',520); w=b.get('w',1.); lift=b.get('lift',0)*.001; col=hexc(b.get('col',p['hair'])); M=hairmat('brow',col,.45,.5,vary=.4)
    a_=np.array([.008,.014,.020,.027,.037,.047,.057,.066]); u_=np.array([.8300,.8285,.8270,.8248,.8236,.8252,.8285,.8318]); h_=np.array([.0026,.0044,.0050,.0048,.0042,.0034,.0024,.0011])*w
    arch=b.get('arch',0)*.001
    def dens(u,v,P,nn):
        a=np.abs(v-SYM); c=np.interp(a,a_,u_)-lift-arch*np.exp(-((a-.047)/.014)**2); h=np.interp(a,a_,h_); return np.exp(-np.abs((u-c)/h)**3.0)*(a>.0065+b.get('apart',0)*.001)*(a<.0655)*(.55+.45*smooth(a,.008,.02))
    r=surf.sample(rng,n*2,dens); pp,nn,tu,tv,uv=surf.at(r); s=np.sign(uv[:,1]-SYM)[:,None]; a=np.abs(uv[:,1]-SYM); c=np.interp(a,a_,u_)-lift; h=np.interp(a,a_,h_); rel=((uv[:,0]-c)/h)[:,None]
    out=tv*s; upw=-tu; k=smooth(a,.008,.026)[:,None]; d=unit(out*(.25+.95*k)+upw*(1.0-.85*k+.55*np.clip(rel,-1,1.))+rng.normal(0,.20,(len(pp),3)))
    L=b.get('len',.085)*(.55+.55*np.sin(np.pi*np.clip(a/.075,0,1)))*rng.uniform(.55,1.15,len(pp)); pts=[pp]
    for i in range(1,6): t=i/5; pts.append(pts[-1]+unit(d+nn*(.38-.55*t)+out*.25*t)*(L/5)[:,None])
    return strands('brow',np.stack(pts,1),.0013*b.get('thick',1),.0004,M)
def beard(p,surf,rng):
    b=p.get('beard'); 
    if not b: return
    bm=beardmap(); M=hairmat('beard',hexc(b.get('col',p['hair'])),.4,.5,vary=.45)
    def dens(u,v,P,nn):
        j=np.clip(((u-U0)*S).astype(int),0,HU-1); i=np.clip(((VB-v)*S).astype(int),0,HV-1); return bm[i,j]*(u>.8)*(.6+.6*np.exp(-((np.abs(v-SYM)/.03)**2)))
    r=surf.sample(rng,b['n'],dens); pp,nn,tu,tv,uv=surf.at(r); a=uv[:,1]-SYM; s=np.sign(a)[:,None]; m=np.exp(-((np.abs(a)/.03)**2))*(uv[:,0]<.908)
    L=b['len']*rng.uniform(.45,1.25,len(pp))*(1-.35*(uv[:,0]<.905)); g=np.array([0,0,-1.]); fl=b.get('lie',.5)
    jc=rng.normal(0,.35,(60,3)); cid=cKDTree(pp[rng.choice(len(pp),60)]).query(pp)[1]
    d=unit(nn*(1-fl)+(tu*.9+tv*s*m[:,None]*.8)*fl+jc[cid]*.5+rng.normal(0,.22,(len(pp),3))); k=3 if L.mean()<.05 else 7; pts=[pp]
    gray=b.get('grey',0)
    for i in range(1,k): t=i/(k-1); pts.append(pts[-1]+unit(d+g*.5*t*(L.mean()>.05)+nn*(.15-.3*t))*(L/(k-1))[:,None])
    Q=np.stack(pts,1); th=b.get('thick',.0010); g_=rng.random(len(Q))<gray
    strands('beard',Q[~g_],th,th*.5,M)
    if g_.any(): strands('beard2',Q[g_],th,th*.5,hairmat('beardg',(.62,.60,.57),.35,.5,vary=.25))
def fuzz(p,surf,rng):
    r=surf.sample(rng,5000,lambda u,v,P,n:(u>.77)*(np.abs(v-SYM)<.13)*(P[:,2]>-1.4)*(1-.9*(np.abs(v-SYM)<.027)*(u>.89)*(u<.925))); pp,nn,tu,tv,uv=surf.at(r); s=np.sign(uv[:,1]-SYM)[:,None]
    d=unit(nn*.5+tu*.7+tv*s*.5+rng.normal(0,.25,(len(pp),3))); L=rng.uniform(.008,.022,len(pp))[:,None]; strands('fuzz',np.stack([pp,pp+d*L*.5,pp+d*L-nn*L*.1],1),.0003,.0001,hairmat('fuzz',(.45,.34,.25),.4,.5))
def proxy(p,V,name,f,tex,mat):
    j=json.load(open(f'{NP}/proxies/{f}')); r=np.array(j['ref_vIdxs']); w=np.array(j['weights'])[...,None]; o=np.array(j['offsets']); P=(V[r]*w).sum(1)+B(o)
    fc=j['faces']; F_=[];U_=[]; i=0; uv=np.array(j['uvs'][0]).reshape(-1,2)
    while i<len(fc):
        t=fc[i]; i+=1; n=4 if t&1 else 3; q=fc[i:i+n]; i+=n
        if t&2: i+=1
        if t&8: U_+=[uv[a] for a in fc[i:i+n]]; i+=n
        if t&32: i+=n
        F_.append(q)
    o=mesh(name,P,F_,uv=U_,mat=mat); return o
def mouth(p,V):
    M=Mat('teeth'); uv=M.n('UVMap'); t=M.img(NP+'/proxies/teeth/Teeth_Base/textures/teeth.png',vec=uv.outputs[0]); h=M.n('HueSaturation',_Saturation=.9,_Value=p.get('teeth',.72)); M.l(t.outputs[0],h.inputs['Color']); b=M.principled(Roughness=.22,Subsurface_Weight=.4,Subsurface_Scale=.012,Subsurface_Radius=(1,.6,.4)); M.l(h.outputs[0],b.inputs['Base Color'])
    proxy(p,V,'teeth','teeth/Teeth_Base/Teeth_Base.json',None,M.m)
    M=Mat('tongue'); uv=M.n('UVMap'); t=M.img(NP+'/proxies/tongue/tongue01/textures/tongue01_diffuse.png',vec=uv.outputs[0]); h=M.n('HueSaturation',_Saturation=1.1,_Value=.55); M.l(t.outputs[0],h.inputs['Color']); b=M.principled(Roughness=.28,Subsurface_Weight=.5,Subsurface_Scale=.02); M.l(h.outputs[0],b.inputs['Base Color'])
    o=proxy(p,V,'tongue','tongue/tongue01/tongue01.json',None,M.m); m=o.modifiers.new('s','SUBSURF'); m.levels=m.render_levels=1
def head(p,look,maps,W,rest=None):
    V=pose(shape(p,*look),p); R=V if rest is None else rest; keep=[i for i,f in enumerate(F) if R[f,2].max()>-1.2 or (R[f,2].max()>-2.05 and np.hypot(R[f,0].mean(),R[f,1].mean()-.92)<1.0)]
    ids=np.unique(np.concatenate([F[i] for i in keep])); re=np.zeros(len(V),int); re[ids]=np.arange(len(ids))
    o=mesh('head',V[ids],[re[F[i]] for i in keep],uv=T[np.concatenate([FT[i] for i in keep])],mat=skinmat('skin',maps,p))
    o.modifiers.new('s','SUBSURF').levels=3; o.modifiers['s'].render_levels=3; bpy.context.view_layer.update()
    # fold the skin where the lines are
    s=Surf(o); m=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); uv=np.empty(len(m.loops)*2,np.float32); m.uv_layers[0].data.foreach_get('uv',uv); uv=uv.reshape(-1,2); li=np.empty(len(m.loops),np.int32); m.loops.foreach_get('vertex_index',li)
    vu=np.zeros((len(m.vertices),2)); vu[li]=uv; h=ndi.map_coordinates(ndi.gaussian_filter(W,2.5),[(VB-vu[:,1])*S,(vu[:,0]-U0)*S],order=1,mode='constant')
    X=s.v+s.n*(h*p.get('fold',.010))[:,None]; m.vertices.foreach_set('co',X.astype(np.float32).ravel()); m.update(); o.modifiers.clear(); o.data=m; m.shade_smooth()
    return o,V,Surf(o)

def setup(res,spp,seed=0):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    s=bpy.context.scene; s.render.engine='CYCLES'; c=s.cycles; c.device='CPU'; c.samples=spp; c.use_denoising=True; c.denoiser='OPENIMAGEDENOISE'; c.denoising_prefilter='ACCURATE'; c.use_adaptive_sampling=True; c.adaptive_threshold=.02; c.seed=seed
    c.max_bounces=10; c.transparent_max_bounces=24; c.caustics_reflective=c.caustics_refractive=False; c.sample_clamp_indirect=4; c.filter_width=1.3
    s.render.resolution_x=s.render.resolution_y=res; s.render.film_transparent=True; s.render.threads_mode='FIXED'; s.render.threads=2
    s.view_settings.view_transform='AgX'; s.view_settings.exposure=.22; s.view_settings.look='AgX - Medium High Contrast'; s.render.image_settings.file_format='PNG'; s.render.image_settings.color_mode='RGBA'; s.render.image_settings.color_depth='16'
    s.cycles_curves.shape='THICK'; s.cycles_curves.subdivisions=3
    w=bpy.data.worlds.new('w'); s.world=w; w.use_nodes=True; w.node_tree.nodes['Background'].inputs[0].default_value=(.35,.42,.5,1); w.node_tree.nodes['Background'].inputs[1].default_value=.10
    return s
def area(loc,e,size,col=(1,1,1),at=(0,-.2,-.2),shape=None):
    l=bpy.data.lights.new('l','AREA'); l.energy=e; l.size=size; l.color=col
    if shape: l.shape='RECTANGLE'; l.size_y=shape
    o=bpy.data.objects.new('l',l); o.location=loc; o.rotation_euler=(Vector(at)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); link(o); return l
def lights(p):
    k=p.get('key',1); kz=p.get('keyz',5.2)
    area((-2.2,-13.,1.6),26*k,.9,(1,.97,.92))
    area((-6.0,-9.5,kz),1500*k,3.2,(1,.93,.85)); area((5.5,-9,.5),260*k,6,(.75,.87,1)); area((7,5.5,4.5),p.get('rim',800 if p.get('hat')=='helmet' else 420),2.6,(.55,.76,1)); area((-7.5,6,2.5),420,2,(.6,.8,1)); area((0,-7,-6.5),60*k,3,(.5,.85,1))
def camera(p):
    c=bpy.data.cameras.new('c'); o=link(bpy.data.objects.new('c',c)); bpy.context.scene.camera=o; top,bot=p.get('frame',(1.36,-2.12)); d=14.; o.location=(p.get('pan',0),-d,(top+bot)/2); o.rotation_euler=(math.pi/2,0,0); c.angle=2*math.atan((top-bot)/2/(d-.1))
    c.dof.use_dof=True; c.dof.focus_distance=d-.16; c.dof.aperture_fstop=1.3

_n3={}
def noise3(P,f,seed=0,octaves=1):
    """smooth noise anywhere in space, about -1..1"""
    if seed not in _n3: _n3[seed]=ndi.gaussian_filter(np.random.default_rng(1000+seed).standard_normal((48,48,48)),.8,mode='wrap'); _n3[seed]/=_n3[seed].std()*2
    P=np.asarray(P)*f; r=0; a=1
    for o in range(octaves): r=r+a*ndi.map_coordinates(_n3[seed],[P[...,0]+7.3*o,P[...,1]+3.1*o,P[...,2]+5.7*o],order=3 if o==0 else 1,mode='grid-wrap'); P=P*2.03; a*=.5
    return r
# ---------------------------------------------- what things are made of
def cloth(name,col,rough=.88,sheen=.25,weave=48.,bump=.35,wear=.25):
    """woven, so it is dull: no shine to speak of, a little fuzz at the edges, a thread too fine to see one by one and a colour that is never quite even"""
    M=Mat(name); b=M.principled(Roughness=min(1,rough+.1),Sheen_Weight=sheen*1.1,Sheen_Roughness=.4,Sheen_Tint=(.9,.95,1.),IOR=1.3,Specular_IOR_Level=.07); c=M.n('TexCoord')
    n=M.n('TexNoise',_Scale=3.,_Detail=6.,_Roughness=.65); M.l(c.outputs['Object'],n.inputs[0]); f=M.n('TexNoise',_Scale=weave*3.2,_Detail=2.,_Roughness=.7); M.l(c.outputs['Object'],f.inputs[0])
    r=M.n('ValToRGB'); e=r.color_ramp.elements; e[0].position=.3; e[1].position=.72; e[0].color=(*(np.array(col)*(1-wear)),1); e[1].color=(*(np.array(col)*(1+wear*.8)),1); M.l(n.outputs[0],r.inputs[0])
    th=M.n('MapRange',_From_Min=.3,_From_Max=.7,_To_Min=.80,_To_Max=1.20); M.l(f.outputs[0],th.inputs[0]); t=M.n('VectorMath',operation='SCALE'); M.l(r.outputs[0],t.inputs[0]); M.l(th.outputs[0],t.inputs['Scale'])
    at=M.n('Attribute',attribute_name='seam'); mx=M.n('Mix',data_type='RGBA',blend_type='MULTIPLY'); M.l(at.outputs['Fac'],mx.inputs[0]); M.l(t.outputs[0],mx.inputs[6]); mx.inputs[7].default_value=(.50,.50,.50,1); M.l(mx.outputs[2],b.inputs['Base Color'])
    bu=M.n('Bump',_Strength=min(1,bump*.9),_Distance=.008); M.l(f.outputs[0],bu.inputs['Height']); M.l(bu.outputs[0],b.inputs['Normal']); return M.m
def hard(name,col,rough=.4,metal=0.,coat=0.,wear=.5,scratch=True):
    M=Mat(name); b=M.principled(Base_Color=col,Roughness=rough,Metallic=metal,Coat_Weight=coat,Coat_Roughness=.12); 
    if scratch:
        c=M.n('TexCoord'); n=M.n('TexNoise',_Scale=5.,_Detail=8.,_Roughness=.7); M.l(c.outputs['Object'],n.inputs[0]); r=M.n('MapRange',_From_Min=.3,_From_Max=.7,_To_Min=max(.05,rough-.13*wear),_To_Max=rough+.25*wear); M.l(n.outputs[0],r.inputs[0]); M.l(r.outputs[0],b.inputs['Roughness'])
        v=M.n('ValToRGB'); e=v.color_ramp.elements; e[0].position=.28; e[1].position=.5; e[0].color=(*(np.array(col)*(1-.35*wear)),1); e[1].color=(*col,1); M.l(n.outputs[0],v.inputs[0]); M.l(v.outputs[0],b.inputs['Base Color'])
    return M.m
def gold(): return hard('gold',(.88,.50,.07),.52,.45,0,.15)
# ---------------------------------------------- shapes
def grid(P,close=False,flip=False):
    n,k=P.shape[:2]; f=[]
    for i in range(n-1+(1 if close else 0)):
        for j in range(k-1):
            a=i*k+j; b=((i+1)%n)*k+j; f.append((a,b,b+1,a+1) if not flip else (a,a+1,b+1,b))
    return P.reshape(-1,3),f
def sweep(name,path,side,up,prof,mat,close=False,caps=True):
    """prof: closed outline (m,2) in side/up"""
    m=len(prof); P=path[:,None]+side[:,None]*prof[None,:,0:1]+up[:,None]*prof[None,:,1:2]; n=len(path); f=[(i*m+j,i*m+(j+1)%m,((i+1)%n)*m+(j+1)%m,((i+1)%n)*m+j) for i in range(n if close else n-1) for j in range(m)]
    if caps and not close: f+=[tuple(range(m-1,-1,-1)),tuple(range((n-1)*m,n*m))]
    return mesh(name,P.reshape(-1,3),f,mat=mat)
def outline(w,h,r,k=5):
    q=[]
    for cx,cy,a0 in ((w/2-r,h/2-r,0),(-w/2+r,h/2-r,90),(-w/2+r,-h/2+r,180),(w/2-r,-h/2+r,270)):
        for a in np.linspace(a0,a0+90,k): q.append((cx+r*math.cos(math.radians(a)),cy+r*math.sin(math.radians(a))))
    return np.array(q)
def tube(name,pts,r,mat,k=60,m=14):
    from scipy.interpolate import splprep,splev
    p=np.array(pts,float); t,_=splprep(p.T,s=0,k=min(3,len(p)-1)); q=np.stack(splev(np.linspace(0,1,k),t),-1); d=unit(np.gradient(q,axis=0)); s=unit(np.cross(d,[.1,.2,1.])); u=np.cross(d,s); a=np.linspace(0,2*np.pi,m,endpoint=False); R=np.broadcast_to(np.asarray(r),(k,)) if np.ndim(r)==0 else np.interp(np.linspace(0,1,k),np.linspace(0,1,len(r)),r)
    P=q[:,None]+(np.cos(a)[None,:,None]*s[:,None]+np.sin(a)[None,:,None]*u[:,None])*R[:,None,None]; f=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j) for i in range(k-1) for j in range(m)]+[tuple(range(m)),tuple(range((k-1)*m,k*m))]
    return mesh(name,P.reshape(-1,3),f,mat=mat)
def blobby(name,c,r,e,mat,rot=None,n=40,tf=None):
    """a rounded box: e from 1 (ball) to 0 (box)"""
    u,v=np.meshgrid(np.linspace(-np.pi/2,np.pi/2,n),np.linspace(-np.pi,np.pi,2*n,endpoint=False),indexing='ij'); s=lambda a:np.sign(a)*np.abs(a)**e
    P=np.stack([s(np.cos(u))*s(np.cos(v)),s(np.cos(u))*s(np.sin(v)),s(np.sin(u))],-1)*np.array(r); 
    if rot is not None: P=P@np.array(rot).T
    P=P+np.array(c); P=tf(P) if tf else P
    m=2*n; f=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j) for i in range(n-1) for j in range(m)]; return mesh(name,P.reshape(-1,3),f,mat=mat)
def onwards(p,q):
    """what takes a point of the head as p holds it to where it is as q holds it"""
    a,b=rigid(p),rigid(q); c=a(np.zeros(3)[None])[0]; A=np.stack([a(np.eye(3)[i][None])[0]-c for i in range(3)],1); return lambda X: b((np.asarray(X)-c)@A)
def rigid(p):
    def f(P):
        sh=P.shape; Q=P.reshape(-1,3); H=pose(np.concatenate([Q*[1,1,0]+[0,0,5.]]),p)  # far above the neck everything turns together
        # same turn, without the lift
        R=pose(np.array([[0,0,5.],[1,0,5],[0,1,5],[0,0,6]]),p); o=R[0]; M=np.stack([R[1]-o,R[2]-o,R[3]-o],1); c=np.array([0,.75,-1.1]); return ((Q-c)@M.T+c).reshape(sh)
    return f
def sdfmesh(name,f,lo,hi,h,mat,tf,smooth_it=0):
    ax=[np.arange(a,b,h,dtype=np.float32) for a,b in zip(lo,hi)]; X,Y,Z=np.meshgrid(*ax,indexing='ij'); d=f(X,Y,Z); v,t,_,_=measure.marching_cubes(d,0,spacing=(h,)*3); v=v+np.array(lo); o=mesh(name,tf(v),t[:,::-1],mat=mat); m=o.modifiers.new('s','SMOOTH'); m.factor=.5; m.iterations=8; return o,v
# ---------------------------------------------- clothes
class Cloth:
    def __init__(s,o):
        m=o.data; s.o=o; n=len(m.vertices); v=np.empty(n*3,np.float32); m.vertices.foreach_get('co',v); s.v=v.reshape(-1,3).astype(float); s.t=BVHTree.FromPolygons(s.v.tolist(),[tuple(q.vertices) for q in m.polygons])
    def front(s,x,z):
        x,z=np.broadcast_arrays(x,z); P=np.zeros(x.shape+(3,)); N=np.zeros_like(P)
        for i in np.ndindex(x.shape):
            l,n,_,_=s.t.ray_cast(Vector((x[i],-6,z[i])),Vector((0,1,0))); 
            if l is None: l,n,_,_=s.t.find_nearest(Vector((x[i],.4,z[i])))
            P[i]=l; n=np.array(n); N[i]=n if n[1]<0 else -n
        return P,N
    def over(s,x,th):
        """points over the shoulder: th 0 is straight in front, 90 straight up"""
        P=[];N=[]
        for a,t in zip(x,th):
            d=Vector((0,-math.cos(math.radians(t)),math.sin(math.radians(t)))); c=Vector((a,1.0,-2.7)); l,n,_,_=s.t.ray_cast(c+d*5,-d); l=l or c; P.append(l); N.append(n if n and n.dot(d)>0 else (-n if n else d))
        P=np.array(P); N=np.array(N); P=ndi.gaussian_filter1d(P,2,axis=0,mode='nearest'); return P,unit(ndi.gaussian_filter1d(N,3,axis=0,mode='nearest'))
def torso(p,V,col,mat,loose=.07,folds=1.,seams=(),neck=(-1.62,-1.0),seed=3,name='jacket'):
    """cloth over the shoulders and chest: the body, filled out, smoothed, folded and sewn"""
    keep=[f for f in F if V[f,2].min()>-3.6 and (V[f,2].max()<neck[0]+(neck[1]-neck[0])*smooth(V[f,1].mean(),.2,1.5) )]
    ids=np.unique(np.concatenate([np.array(f) for f in keep])); re=np.zeros(len(V),int); re[ids]=np.arange(len(ids)); o=mesh(name,V[ids],[re[f] for f in keep],mat=mat); o.modifiers.new('s','SUBSURF').levels=1
    from scipy.sparse import coo_matrix,diags
    def grab(o):
        bpy.context.view_layer.update(); m=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data=m; n=len(m.vertices); v=np.empty(n*3,np.float32); m.vertices.foreach_get('co',v); nn=np.empty(n*3,np.float32); m.vertex_normals.foreach_get('vector',nn); e=np.empty(len(m.edges)*2,np.int32); m.edges.foreach_get('vertices',e); return m,v.reshape(-1,3).astype(float),nn.reshape(-1,3).astype(float),e.reshape(-1,2)
    m,v,n,e=grab(o); N=len(v); A=coo_matrix((np.ones(len(e)*2),(np.r_[e[:,0],e[:,1]],np.r_[e[:,1],e[:,0]])),shape=(N,N)).tocsr(); D=diags(1/np.maximum(np.asarray(A.sum(1)).ravel(),1)); L=D@A
    w=v+n*loose
    for _ in range(14): w=w*.4+.6*(L@w)
    w+=n*loose*.35; m.vertices.foreach_set('co',w.astype(np.float32).ravel()); m.update(); o.modifiers.new('s','SUBSURF').levels=3; o.modifiers['s'].levels=3
    m,v,n,e=grab(o); x,y,z=v.T; s=np.sign(x); ax=np.abs(x)
    def ridge(d,f1,f2,sd):
        """long folds that run along d"""
        d=np.array(d,float)/np.linalg.norm(d); D=np.stack([s*d[0],0*x+d[1],0*x+d[2]],-1); al=(v*D).sum(1)[:,None]*D; q=(v-al)*f1+al*f2; r=noise3(q,1.,sd); return 1-np.abs(r)*1.8
    h=.040*noise3(v,.9,seed)+.016*noise3(v,2.3,seed+1)
    h+=.040*ridge((.55,0,-1),2.6,.55,seed+2)*smooth(ax,.35,1.1)+.028*ridge((-.5,0,-1),3.4,.7,seed+3)*smooth(ax,.9,1.6)+.022*ridge((1,0,.25),3.0,.6,seed+4)*smooth(ax,1.2,.3)*smooth(z,-1.7,-2.3)
    h+=.010*ridge((.8,0,-1),7,1.3,seed+5)*smooth(noise3(v,1.1,seed+6),-.2,.5)+.005*ridge((-.3,0,-1),9,1.8,seed+7)*smooth(noise3(v,1.3,seed+8),0,.6); 
    def crease(cx,cz,a0,a1,n,r0,r1,sd):
        """cloth pulled out of one place: sharp folds that fan out from it, each its own length, between two angles (0 is outwards, 90 up)"""
        dx,dz=ax-cx,z-cz; rr=np.hypot(dx,dz); an=np.degrees(np.arctan2(dz,dx))+14*noise3(v,1.3,sd); g=np.random.default_rng([seed,sd]); o=0
        for q in (-1,1):
            for c in np.linspace(a0,a1,n)+g.uniform(-9,9,n):
                wd=g.uniform(3.,5.5)*(1+.5/np.maximum(rr,.3)); e=(an-c)/wd; L=g.uniform(.6,1.)*(r1-r0)+r0; o=o+(s==q)*g.uniform(.5,1)*(np.exp(-np.abs(e)**1.35)-.55*np.exp(-((e-1.7)/1.1)**2))*smooth(rr,r0,r0+.2)*smooth(rr,L,L-.45)
        return o
    k=p.get('creases',1.); h+=k*(.075*crease(1.42,-2.75,62,158,6,.18,1.15,21)+.050*crease(.95,-3.3,70,120,4,.3,1.3,22)+.055*crease(1.62,-1.50,205,290,5,.05,.75,23)); h=np.maximum(h*folds,-.04-.05*smooth(ax,.9,1.3)); seam=np.zeros(len(v))
    for kind,a in seams:
        if kind=='x': d=np.abs(x-a)
        elif kind=='ax': d=np.abs(ax-(a+.10*(z+2)))          # down the chest, both sides
        elif kind=='yoke': d=np.abs(z-(a+.18*(ax-.6)))+10*(y>1.0)
        elif kind=='arm': d=np.abs(ax-(a-.22*(z+1.9)**2))+10*(z>-1.35)
        g=np.exp(-(d/.014)**2); h-=.022*g; h+=.010*np.exp(-((d-.035)/.02)**2); seam=np.maximum(seam,g*.8); st=np.exp(-((d-.045)/.006)**2); seam=np.maximum(seam,.35*st)
    X=v+n*h[:,None]; m.vertices.foreach_set('co',X.astype(np.float32).ravel()); m.attributes.new('seam','FLOAT','POINT').data.foreach_set('value',seam.astype(np.float32)); m.update(); m.shade_smooth(); return Cloth(o)
def around(p,V,z0,z1,gap0,gap1,n=180,k=14,start=0.,axis=(0,.92)):
    """how far the neck reaches in every direction at a height that goes from z=(front,back); gives a band n x k x 3"""
    from functools import reduce
    bv=BVHTree.FromPolygons(V[:13380].tolist(),[tuple(f) for f in F if V[f,2].min()>-3 and V[f,2].max()<-.3]); a=np.linspace(start,2*np.pi-start,n); c=np.cos(a); hb=(1-c)/2
    cx=p.get('neckx',0); out=np.zeros((n,k,3)); 
    def ray(z,g):
        r=np.zeros(n)
        for i in range(n):
            l=bv.ray_cast(Vector((cx,axis[1],z[i])),Vector((math.sin(a[i]),-math.cos(a[i]),0)),3); r[i]=l[3] if l[3] else .7
        r=np.minimum(r,.95); return ndi.gaussian_filter1d(r,7,mode='nearest')+g
    zb=z0[0]+(z0[1]-z0[0])*hb**1.3; zt=z1[0]+(z1[1]-z1[0])*hb**1.3; rt=ray(zt,gap1); rb=np.maximum(ray(zb,gap0),rt)
    for j in range(k): t=j/(k-1); r=rb*(1-t)+rt*t-.03*math.sin(math.pi*t); z=zb*(1-t)+zt*t; out[:,j]=np.stack([cx+np.sin(a)*r,axis[1]-c*r,z],-1)
    return out,a
def thick(name,O,t,mat,seamrow=None):
    """a sheet n x k x 3 with a rolled edge, thickness t inwards"""
    n,k=O.shape[:2]; du=np.gradient(O,axis=0); dv=np.gradient(O,axis=1); N=unit(np.cross(du,dv)); c=O.mean((0,1)); 
    if ((O-c)*N).sum(-1).mean()<0: N=-N
    I=O-N*t; r=[]; kk=4
    top=O[:,-1]*.5+I[:,-1]*.5; up=unit(O[:,-1]-O[:,-2])
    for q in np.linspace(0,np.pi,7)[1:-1]: r.append(top+(O[:,-1]-top)*math.cos(q)+up*t*.5*math.sin(q))
    P=np.concatenate([O]+[a[:,None] for a in r]+[I[:,::-1]],1); v,f=grid(P); m=P.shape[1]; n_=len(P); f+= [tuple(range(m)),tuple(range((n_-1)*m,n_*m))[::-1]]
    o=mesh(name,v,f,mat=mat); s=np.zeros(P.shape[:2]); 
    if seamrow: s[:,seamrow]=.5; 
    o.data.attributes.new('seam','FLOAT','POINT').data.foreach_set('value',s.astype(np.float32).ravel()); return o
def stand_collar(p,V,mat,z0=(-1.80,-1.22),z1=(-1.43,-.80),gap=(.09,.085),open_=.10,t=.045,edge=None,wr=.012,seed=5):
    O,a=around(p,V,z0,z1,*gap,start=open_,n=260,k=18); f=np.minimum(a-a[0],a[-1]-a)
    # round the front corners off
    cr=np.exp(-(f/.10)**2)*.10; dz=np.linspace(0,1,O.shape[1])**2; O[...,2]-=cr[:,None]*dz
    tt=np.linspace(1,0,O.shape[1])[None,:]; O[...,:2]-=unit((O-np.array([0,.92,0]))*[1,1,0])[...,:2]*(np.exp(-(f/.30)**2)[:,None]*tt*.13)[...,None]
    O[...,:2]+=(unit((O-np.array([0,.92,0]))[...,:2])*(noise3(O,2.2,seed)+.6*noise3(O*[1,1,2],4.5,seed+1))[...,None])*wr; O=ndi.gaussian_filter(O,(1,1,0),mode='nearest')
    o=thick('collar',O,t,mat,seamrow=O.shape[1]-3); return O
def fold_collar(p,V,C,mat,z0=(-1.86,-1.2),z1=(-1.50,-.82),drop=.50,out=.16,open_=.22,t=.035,point=.22,seed=7):
    O,a=around(p,V,z0,z1,.07,.07,start=open_,n=240,k=10); thick('stand',O,t,mat); f=np.minimum(a-a[0],a[-1]-a); w=np.exp(-(f/.42)**2); top=O[:,-1]; rad=top-np.array([0,.92,0]); rad[:,2]=0; rad=unit(rad); k=16; L=np.zeros((len(a),k,3))
    for j in range(k):
        q=j/(k-1); g=math.sin(min(1,q*3.2)*math.pi/2); L[:,j]=top+rad*((.035+(out+.10*w)*q)*g)[:,None]*1.+np.array([0,0,1.])*(.035*math.sin(min(1,q*3)*math.pi)-(q**1.15)*(drop+point*w))[:,None]
        L[:,j]+=np.stack([np.sign(top[:,0])*point*.8*w*q,0*w,0*w],-1)
    # keep it off the cloth below
    for i in range(len(a)):
        for j in range(4,k):
            l,nn,_,d=C.t.find_nearest(Vector(L[i,j])); l=np.array(l); nn=np.array(nn); nn=nn if nn@rad[i]+nn[2]*.5>0 else -nn; h=(L[i,j]-l)@nn
            if h<.035: L[i,j]+=nn*(.035-h)
    L+=(rad[:,None]*noise3(L,2.4,seed)[...,None])*.018; L=ndi.gaussian_filter(L,(1.5,.8,0),mode='nearest'); o=thick('leaf',L[:,::1],t,mat,seamrow=k-3); return L
def patch(C,cx,cz,w,h,lift,mat,r=.03,rot=0.,puff=.012,n=12,shapef=None,name='patch'):
    """a flat thing sewn on, seen from in front: centre, width and height as the camera sees them"""
    q=outline(w,h,r,6); small=name!='patch'; rings=[1.,.97,.9] if small else [1.,.97,.9,.6,.3,0]; hh=[0,.7,1,1,1,1][:len(rings)]; P=[];c,s=math.cos(rot),math.sin(rot); X=[];Z=[]
    for g in rings: X.append(cx+(q[:,0]*c-q[:,1]*s)*g); Z.append(cz+(q[:,0]*s+q[:,1]*c)*g)
    X=np.array(X);Z=np.array(Z); B_,N=C.front(X,Z); nm=unit(N.mean((0,1))); # as a board: fit a plane, and bend a little with the cloth
    A=np.stack([X.ravel(),Z.ravel(),np.ones(X.size)],-1); k_,*_=np.linalg.lstsq(A,B_[...,1].ravel(),rcond=None); y=(A@k_).reshape(X.shape); y=y if name!='patch' else y*.6+ndi.gaussian_filter(B_[...,1],(1,2))*.4; P=np.stack([X,y,Z],-1)+nm*(lift+puff*np.array(hh))[:,None,None]
    m=len(q); f=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j) for i in range(len(rings)-1) for j in range(m)]; base=P[0]-nm*lift*1.3; V_=np.concatenate([base[None],P]); f=[(i*m+j,i*m+(j+1)%m,(i+1)*m+(j+1)%m,(i+1)*m+j) for i in range(len(rings)) for j in range(m)]
    if small: f.append(tuple(range((len(rings))*m,(len(rings)+1)*m)))
    return mesh(name,V_.reshape(-1,3),f,mat=mat,smooth_=not small)
def rank(C,kind,x,z,back,sides=(1,-1)):
    G=gold()
    for s in sides:
        t=-.03*s
        if kind=='captain': bars=[.064]*4; gap=.052; w=.36
        elif kind=='ltcdr': bars=[.078,.030,.078]; gap=.056; w=.36
        if kind in('captain','ltcdr'):
            H=sum(bars)+gap*(len(bars)-1); patch(C,s*x,z,w+.10,H+.12,.038,back,r=.035,rot=t); y=z+H/2
            for b in bars: cz=y-b/2; patch(C,s*x-math.sin(t)*(cz-z),cz,w,b,.058,G,r=min(.014,b*.45),rot=t,puff=.014,name='bar'); y-=b+gap
        elif kind=='sergeant':
            patch(C,s*x,z,.46,.50,.038,back,r=.04,rot=t)
            for i in range(3):
                cz=z+.115-i*.118
                for q in (1,-1): patch(C,s*x+q*.088,cz-.036+.0,.208,.062,.058,G,r=.006,rot=-q*.48,puff=.014,name='chevron')
def strap(C,xs,ths,w,mat,t=.028,lift=.02):
    th=np.linspace(*ths,46); x=np.interp(np.linspace(0,1,46),np.linspace(0,1,len(xs)),xs); P,N=C.over(x,th); T_=unit(np.gradient(P,axis=0)); S_=unit(np.cross(T_,N)); N=np.cross(S_,T_); N=np.where((N*(P-np.array([0,1.,-2.7]))).sum(1)[:,None]<0,-N,N)
    prof=outline(w,t,t*.45,3); o=sweep('strap',P+N*(lift+t/2),S_,N,prof,mat)
    return P+N*(lift+t),S_,N,T_
def panel(C,xs,ths,w,mat,t=.03,lift=.05,k=16):
    """a wide piece of cloth that goes over the shoulder and follows what is under it"""
    th=np.linspace(*ths,46); x=np.interp(np.linspace(0,1,46),np.linspace(0,1,len(xs)),xs); G=[];H=[]
    for e in np.linspace(-.5,.5,k): P,N=C.over(x+e*w,th); G.append(P); H.append(N)
    G=ndi.gaussian_filter(np.array(G),(1.6,2.5,0),mode='nearest'); N=unit(ndi.gaussian_filter(np.array(H),(3,4,0),mode='nearest')); return thick('panel',(G+N*(lift+t)).transpose(1,0,2),t,mat)
def zipper(C,z0,z1,x=0.,w=.07,metal=None,tape=None):
    z=np.linspace(z0,z1,70); P,N=C.front(x+0*z,z); P[:,1]=ndi.gaussian_filter1d(P[:,1],4,mode='nearest'); N=unit(ndi.gaussian_filter1d(N,6,axis=0,mode='nearest')); T_=unit(np.gradient(P,axis=0)); S_=unit(np.cross(T_,N)); sweep('tape',P+N*.012,S_,N,outline(w*1.9,.014,.006,3),tape); 
    L=np.r_[0,np.cumsum(np.linalg.norm(np.diff(P,axis=0),axis=1))]; 
    for i,l in enumerate(np.arange(.01,L[-1],.020)):
        q=np.array([np.interp(l,L,P[:,k]) for k in range(3)])+np.array([np.interp(l,L,N[:,k]) for k in range(3)])*.024; k=min(len(S_)-1,int(l/L[-1]*69)); blobby('tooth',q+S_[k]*(.011 if i%2 else -.011),(.020,.010,.007),.3,metal,n=6)

def rbox(X,Z,cx,cz,hw,hh,r):
    a=np.abs(X-cx)-(hw-r); b=np.abs(Z-cz)-(hh-r); return np.hypot(np.maximum(a,0),np.maximum(b,0))+np.minimum(np.maximum(a,b),0)-r
def smin(a,b,k): h=np.clip(.5+.5*(b-a)/k,0,1); return b*(1-h)+a*h-k*h*(1-h)
def helmet(p,V,surf,rng):
    tf=rigid(p); h=.022; C0=np.array([0,.66,.12]); R=np.array([.985,1.14,1.24]); wide=p.get('helm',1.)
    R=R*wide; lo=(-1.45,-.95,-1.25); hi=(1.45,2.2,1.85)
    def ell(X,Y,Z,g=0.):
        a=(np.abs(X/(R[0]+g))**2.25+np.abs((Y-C0[1])/(R[1]+g))**2.25+np.abs((Z-C0[2])/(R[2]+g))**2.15); return (a**(1/2.2)-1)*(R.mean()+g)
    def body(X,Y,Z): 
        e=ell(X,Y,Z); c=np.sqrt(((np.abs(X)-.82)/.29)**2+((Y-.72)/.46)**2+((Z+.26)/.56)**2); c=(c-1)*.33; return smin(e,c,.14)
    def hole(X,Y,Z): return np.maximum(rbox(X,Z,0,-.66,.685-.07*smooth(Z,-.2,-.9),1.06,.42),Y-(.42+.25*smooth(Z,-.3,-.9)))
    def bottom(X,Y,Z): return -(Z-(-.86+.34*smooth(Y,.6,1.7)))
    shell=lambda X,Y,Z:np.maximum(np.maximum(np.abs(body(X,Y,Z)+.05)-.05,-hole(X,Y,Z)),bottom(X,Y,Z))
    def roll(X,Y,Z):
        b=body(X,Y,Z)+.05; H=hole(X,Y,Z); B_=bottom(X,Y,Z); cut=np.maximum(-H,B_); return np.hypot(b,cut)-.062
    def pad(X,Y,Z): b=body(X,Y,Z); return np.maximum(np.maximum(np.abs(b+.20)-.09,-(hole(X,Y,Z)-.035)),bottom(X,Y,Z)+.05)
    paint=hexc(p.get('paint','8f959a')); mk=hexc(p['mark']); 
    # paint: stripe and wear, looked up from the place on the helmet
    def painted(name,base,rough=.42):
        M=Mat(name); b=M.principled(Roughness=rough,Coat_Weight=.15,Coat_Roughness=.2); c=M.n('TexCoord'); n=M.n('TexNoise',_Scale=3.5,_Detail=9.,_Roughness=.72); M.l(c.outputs['Object'],n.inputs[0]); v=M.n('ValToRGB'); e=v.color_ramp.elements; e[0].position=.30; e[1].position=.52; e[0].color=(.55,.53,.50,1); e[1].color=(1,1,1,1); M.l(n.outputs[0],v.inputs[0])
        at=M.n('Attribute',attribute_name='paint'); o0=tf(np.zeros(3)[None])[0]; rx=tf(np.array([[1.,0,0]]))[0]-o0
        dx=M.n('VectorMath',operation='DOT_PRODUCT'); M.l(c.outputs['Object'],dx.inputs[0]); dx.inputs[1].default_value=rx
        ma=lambda op,i,k: (lambda m:(M.l(i,m.inputs[0]),m.inputs[1].__setattr__('default_value',k),m.outputs[0])[2])(M.n('Math',operation=op))
        ax=ma('MINIMUM',ma('ABSOLUTE',ma('SUBTRACT',dx.outputs['Value'],float(o0@rx)),0),.8); mm=M.n('Math',operation='MAXIMUM'); M.l(ax,mm.inputs[0]); M.l(at.outputs['Fac'],mm.inputs[1]); r=M.n('ValToRGB'); q=r.color_ramp; q.interpolation='CONSTANT'; q.elements[0].color=(*mk,1); q.elements[1].position=.13; q.elements[1].color=(*base,1); x=q.elements.new(.15); x.color=(.02,.02,.022,1); x=q.elements.new(.172); x.color=(*base,1); x=q.elements.new(.90); x.color=(*mk,1); M.l(mm.outputs[0],r.inputs[0])
        mx=M.n('Mix',data_type='RGBA',blend_type='MULTIPLY'); mx.inputs[0].default_value=.75; M.l(r.outputs[0],mx.inputs[6]); M.l(v.outputs[0],mx.inputs[7]); M.l(mx.outputs[2],b.inputs['Base Color'])
        sc=M.n('TexNoise',_Scale=26.,_Detail=3.); M.l(c.outputs['Object'],sc.inputs[0]); r=M.n('MapRange',_From_Min=.35,_From_Max=.7,_To_Min=rough-.10,_To_Max=rough+.22); M.l(n.outputs[0],r.inputs[0]); M.l(r.outputs[0],b.inputs['Roughness']); bu=M.n('Bump',_Strength=.10,_Distance=.01); M.l(sc.outputs[0],bu.inputs['Height']); M.l(bu.outputs[0],b.inputs['Normal']); return M.m
    def where(o,f): o.data.attributes.new('paint','FLOAT','POINT').data.foreach_set('value',f.astype(np.float32))
    PM=painted('paint',paint); dark=hard('rubber',(.018,.019,.021),.62,0,0,.4); leather=hard('pad',(.035,.033,.032),.7)
    o,v=sdfmesh('shell',shell,lo,hi,h,PM,tf); x,y,z=v.T; e=np.hypot(y-.72,z+.28); g=.9+(.030-np.abs(e-.30))*.6; where(o,np.where(np.abs(x)>.7,np.clip(g,0,1),0))
    sdfmesh('roll',roll,lo,hi,h,dark,tf); sdfmesh('pad',pad,lo,hi,h*1.2,leather,tf)
    # the visor, pushed up under its cover
    def lens(X,Y,Z): e=ell(X,Y,Z,.0); return np.maximum(np.maximum(np.abs(e-.085)-.028,rbox(X,Z,0,.86,.86-.1*smooth(Z,.9,.3),.52+.0*X,.30)),Y-.55)
    def cover(X,Y,Z): e=ell(X,Y,Z,.0); d=rbox(X,Z,0,1.25,.99-.12*np.abs(X),.60+.02*np.cos(3*X),.25); return np.maximum(np.maximum(np.abs(e-.10)-.05,d),Y-1.35)
    sm=np.array(p.get('lens',(.02,.022,.026))); L=Mat('lens'); b=L.principled(Base_Color=sm,Roughness=.13,Coat_Weight=.5,Coat_Roughness=.10,IOR=1.6); o,_=sdfmesh('lens',lens,(-1.2,-.95,.1),(1.2,.6,1.1),h*.6,L.m,tf); o.modifiers['s'].iterations=30
    PC=painted('cover',paint*p.get('cover',.92),.36); o,v=sdfmesh('cover',cover,lo,hi,h,PC,tf); where(o,0*v[:,0])
    def edge(X,Y,Z): e=ell(X,Y,Z,.0); d=rbox(X,Z,0,1.25,.99-.12*np.abs(X),.60+.02*np.cos(3*X),.25); return np.maximum(np.hypot(e-.11,d)-.030,Y-1.2)
    sdfmesh('coveredge',edge,lo,hi,h,dark,tf)
    steel=hard('steel',(.45,.46,.47),.34,.9,0,.5)
    def onshell(x,z,g=0.):
        y=np.linspace(-.9,.66,800); d=body(np.full(800,x),y,np.full(800,z)); i=np.argmax(d<g); return np.array([x,y[i],z])
    for s in (1,-1):        # visor knobs, strap studs
        q=onshell(s*.80,.56); n_=unit(q-C0); blobby('knob',q+n_*.10,(.085,.085,.085),.55,dark,tf=tf); 
        q=onshell(s*.86,-.62); n_=unit((q-C0)*[1,1,.3]); blobby('bayonet',q+n_*.03,(.05,.10,.075),.35,steel,tf=tf)
    # cup on the ear, and the microphone
    s=p.get('micside',-1); tip=np.array([s*.34,-.53,-.86]); q=onshell(s*.86,-.50); tube('boom',tf(np.array([q+[s*.06,.05,0],q+[s*.05,-.10,-.05],[s*.66,-.56,-.78],tip+[s*.05,.0,0]])),.022,dark); blobby('mic',tip,(.095,.05,.055),.55,dark,tf=tf,rot=None)
def chinstrap(p,V,surf):
    """it lies on the jaw and goes down with it"""
    if not p.get('chinstrap',True): return
    tf=rigid(p); web=cloth('web',(.045,.05,.048),.9,.1,60.); pts=[]
    for a in np.linspace(-1,1,41): pts.append([a*.74,.34-.20*(1-abs(a)**2),-.74-.52*(1-abs(a)**2.4)])
    pts=np.array(pts); still=surf.still or surf; bv=BVHTree.FromPolygons(still.v.tolist(),still.t.tolist()); P=tf(pts); Q=[]
    for q in P:
        l,n,_,d=bv.find_nearest(Vector(q)); l=np.array(l); n=np.array(n); Q.append(l+n*.022 if (q-l)@n<.022 or d<.12 else q)
    for i,q in enumerate(Q):        # under the chin it is pulled up tight
        if abs(pts[i][0])<.60:
            l,n,_,_=bv.ray_cast(Vector((P[i][0],P[i][1]-.12,-2.0)),Vector((0,0,1)),1.6)
            if l is not None: Q[i]=np.array(l)+[0,0,-.02]
    Q=np.array(Q)
    for _ in range(4):      # smooth, and out of the skin again wherever that took it in
        Q=ndi.gaussian_filter1d(Q,2.,axis=0,mode='nearest')
        for i,q in enumerate(Q):
            l,n,_,_=bv.find_nearest(Vector(q)); d=(q-np.array(l))@np.array(n); Q[i]=q+np.array(n)*max(0,.026-d)
    T_=unit(np.gradient(Q,axis=0)); N=unit(np.array([np.array(bv.find_nearest(Vector(q))[1]) for q in Q])); ix=cKDTree(still.v).query(Q,k=12)[1]; Q=Q+ndi.gaussian_filter1d((surf.v-still.v)[ix].mean(1),3,axis=0,mode='nearest')*1.1; N=ndi.gaussian_filter1d(N,3,axis=0,mode='nearest'); S_=unit(np.cross(T_,N)); N=np.cross(S_,T_); 
    sweep('chin',Q,S_,N,outline(.13,.022,.009,3),web)
def arc_band(tf,rx,rz,cy,cz,w,t,mat,lo=0,hi=180,n=90,lean=0.):
    a=np.radians(np.linspace(lo,hi,n)); P=np.stack([rx*np.cos(a),cy+lean*np.sin(a),cz+rz*np.sin(a)],-1); N=unit(np.stack([np.cos(a)/rx,0*a,np.sin(a)/rz],-1)); T_=unit(np.gradient(P,axis=0)); S_=unit(np.cross(T_,N)); q=tf(np.concatenate([P,P+N,P+S_])); k=len(P); return sweep('band',q[:k],unit(q[2*k:]-q[:k]),unit(q[k:2*k]-q[:k]),outline(w,t,t*.45,3),mat)
def headset(p,V,surf,rng):
    """two cups, a band over the hair and a microphone"""
    tf=rigid(p); big=p.get('cups',1.); d=.085*big+.02; black=hard('plastic',(.022,.023,.026),.42,0,.1,.6); foam=hard('foam',(.016,.016,.017),.9); grey=hard('cupside',hexc(p.get('cupcol','3a3f45')),.45,0,.1,.7); steel=hard('steel',(.5,.5,.52),.3,.9)
    u=surf; R=(np.linalg.inv(np.stack([tf(np.eye(3)[i]+[0,.75,-1.1])-tf(np.array([0,.75,-1.1])) for i in range(3)],1)))
    loc=(u.v-np.array([0,.75,-1.1]))@R.T+np.array([0,.75,-1.1]); ear=loc[(loc[:,2]>-.35)&(loc[:,2]<.15)&(loc[:,1]>.35)&(loc[:,1]<1.1)]; top=loc[:,2].max(); ex=p.get('hairh',.10)
    cy,cz=p.get('cupat',(.70,-.10)); X={}
    for s in (1,-1):
        x=np.percentile(ear[ear[:,0]*s>0][:,0]*s,97) ; X[s]=x
        blobby('cushion',[s*(x-.03),cy,cz],(.10*big**.5,.30*big,.36*big),.62,foam,tf=tf); blobby('cup',[s*(x+.06+.05*big),cy,cz],(.10*big,.255*big,.315*big),.55,grey,tf=tf); blobby('cap',[s*(x+.07+.135*big),cy,cz],(.04,.17*big,.22*big),.5,black,tf=tf)
        tube('yoke',tf(np.array([[s*(x+.10+.05*big),cy,cz+.33*big],[s*(x+.11+.05*big),cy-.02,cz+.48*big],[s*(x+.06),cy-.03,cz+.70]])),.028,steel,k=16)
    rx=(X[1]+X[-1])/2+.085; arc_band(tf,rx,top+ex-cz-.45,cy-.03,cz+.45,.20*min(big,1.25),.05,black,2,178); arc_band(tf,rx-.045,top+ex-.05-cz-.45,cy-.03,cz+.45,.24*min(big,1.25),.05,foam,22,158)
    s=p.get('micside',-1); x=X[s]; tip=np.array([s*.37,-.50,-.80]); tube('boom',tf(np.array([[s*(x+.14*big),cy-.12,cz-.20*big],[s*(x+.13),cy-.45,cz-.46],[s*.72,-.18,-.74],tip+[s*.07,.03,0]])),.017,black); blobby('mic',tip,(.10,.058,.062),.7,foam,tf=tf); blobby('hub',[s*(x+.13*big+.03),cy-.05,cz-.14*big],(.05,.09,.09),.6,black,tf=tf)

def uniform(p,V):
    """a service jacket: stand collar, closed down the front"""
    M=cloth('wool',hexc(p['suit']),.9,.35,46.,.4,.14); dk=cloth('dark',hexc(p.get('back','0a0c10')),.8,.1,60.,.3,.1)
    C=torso(p,V,None,M,.075,p.get('folds',.8),seams=[('x',.20),('arm',1.60)],seed=p['seed'])
    trim=cloth('trim',hexc(p.get('trim','20262c')),.7,.1,60.,.2,.1)
    O=stand_collar(p,V,M,z0=p.get('col0',(-1.84,-1.20)),z1=p.get('col1',(-1.42,-.78)),seed=p['seed'],gap=(.09,p.get('roomy',.085)))
    # piping along the top of the collar
    q=O[:,-2]; r=unit((q-np.array([0,.92,0]))*[1,1,0]); tube('piping',q+r*.012,.016,trim,k=200)
    # shoulder straps
    for s in (1,-1): P,S_,N,T_=strap(C,[s*1.74,s*1.62,s*1.42],(58,95),.26,M,.03,.014); blobby('button',P[3]+N[3]*.015,(.04,.04,.04),.9,gold(),n=12)
    if p.get('rank'): rank(C,p['rank'],p.get('rankx',.74),p.get('rankz',-1.94),dk)
    return C

def flightsuit(p,V):
    """a flight suit with a zip, a folded collar and the seat harness over it"""
    M=cloth('suit',hexc(p['suit']),.86,.25,44.,.4,.22); C=torso(p,V,None,M,.085,p.get('folds',1.15),seams=[('ax',1.06),('yoke',-1.70),('arm',1.62)],seed=p['seed'])
    dk=cloth('dark',hexc('101316'),.85,.1,60.,.3,.1); steel=hard('zip',(.55,.55,.56),.35,.85,0,.4); mk=cloth('mark',hexc(p['mark']),.75,.1,60.,.2,.12)
    L=fold_collar(p,V,C,M,seed=p['seed'],**p.get('collar',{})); zipper(C,-2.9,-1.66,0,.07,steel,dk)
    web=cloth('webbing',hexc(p.get('web','2c3030')),.8,.15,70.,.5,.18); edge=cloth('webedge',hexc('15181a'),.85,.1,60.)
    for s in (1,-1):
        P,S_,N,T_=strap(C,[s*.50,s*.56,s*.66,s*.74],(8,98),.30,web,.030,.022); 
        for e in (.105,-.105): sweep('stitch',P+S_*e+N*.002,S_,N,outline(.012,.008,.003,2),edge)
        i=p.get('buckle',15); rot=np.stack([S_[i],T_[i],N[i]],1); blobby('buckle',P[i]+N[i]*.01,(.185,.10,.028),.35,hard('buckle',(.30,.31,.32),.35,.85,0,.7),rot=rot,n=24); blobby('bar',P[i]+N[i]*.035,(.13,.030,.020),.4,edge,rot=rot,n=16)
        # unit colour on the shoulder
        panel(C,[s*1.50,s*1.42,s*1.30],(40,82),.17,mk,.014,.026,8)
    if p.get('rank'): rank(C,p['rank'],p.get('rankx',1.02),p.get('rankz',-1.99),dk)
    return C
def deck(p,V):
    """working clothes for the deck: a jacket, and over it perhaps a vest with bright strips"""
    M=cloth('jacket',hexc(p['suit']),.9,.2,40.,.45,.25); C=torso(p,V,None,M,.10,p.get('folds',1.2),seams=[('yoke',-1.72),('arm',1.62)],seed=p['seed'])
    dk=cloth('dark',hexc('14171a'),.85,.1,60.,.3,.1); steel=hard('zip',(.55,.55,.56),.35,.85,0,.4)
    if p.get('stand'): stand_collar(p,V,M,z0=(-1.84,-1.2),z1=(-1.50,-.84),gap=(.12,.13),open_=.16,t=.06,wr=.03,seed=p['seed'])
    else: fold_collar(p,V,C,M,seed=p['seed'],**p.get('collar',{}))
    if p.get('vest'):
        Vv=cloth('vest',hexc(p['vest']),.8,.15,46.,.4,.16); re=Mat('tape'); b=re.principled(Base_Color=(.62,.64,.64),Roughness=.38,Metallic=.25); ed=cloth('bind',hexc('23262a'),.85,.1,60.)
        for s in (1,-1):
            X=np.array([s*.84,s*.88,s*.95,s*.97]); panel(C,X,(2,100),.90,Vv); panel(C,X+.01*s,(2,100),.24,re.m,.012,.080,8)
            for e in (.45,-.45): panel(C,X+e,(2,100),.05,ed,.045,.045,5)
        zipper(C,-2.9,-1.72,0,.08,steel,dk)
    else: zipper(C,-2.9,-1.72,0,.08,steel,dk)
    return C
OUTFITS={'uniform':uniform,'flightsuit':flightsuit,'deck':deck}
HATS={'helmet':helmet,'headset':headset}

def scalp(p,surf,rng,move=lambda X:X):
    """grown on the head as it is in the first row, and then moved, so that it is the same hair in all of them"""
    col=hexc(p['hair']); M=hairmat('hair',col,p.get('hairrough',.34),.45,coat=.03,vary=.45); D=scalp_density(p); st=p['style']; grey=p.get('grey',.05); z0=p.get('hairtop',.35)
    def put(X,g,r0=.0013):
        X=move(X); strands('hair',X[~g],r0,.0005,M); g.any() and strands('hair2',X[g],r0,.0005,hairmat('hairg',hexc(p.get('greycol','a8a49e')),.36,.45,vary=.3))
    if st=='tied':
        D0=D; D=lambda u,v,P,n:smooth(D0(u,v,P,n),.12,.95)**1.6
        bun=p.get('bun',np.array([0,1.95,.10])); tf=rigid(p); bun=tf(np.array([bun]))[0]
        r=surf.sample(rng,p.get('nhair',46000),D); P,n,*_=surf.at(r); L=np.minimum(np.linalg.norm(P-bun,axis=1)*1.25,2.3)*rng.uniform(.85,1.1,len(P)); part=p.get('part',0)
        def f(q,nn): d=unit(bun-q); return unit(d+np.array([0,.25,.28])*smooth(q[:,1],.8,-.2)[:,None]+np.stack([.35*np.sign(q[:,0]-part)*smooth(np.abs(q[:,0]-part),.5,0)*(part!=0),0*q[:,0],0*q[:,0]],-1))
        X=grow(surf,r,rng,L,f,k=22,lift=.25,stiff=.35,rough=.05,clump=60,pull=.35-.2*(not p.get('puff')),curl=p.get('curl',0),offs=p.get('hairh',.07)*rng.random(len(P))**.8*(1 if not part else .3+.7*smooth(np.abs(P[:,0]-part),0,.45)),gap=.006)
        far=cKDTree(surf.v).query(X.reshape(-1,3))[0].reshape(X.shape[:2]).max(1); X=X[far<p.get('hairh',.07)+.10]; put(X,rng.random(len(X))<grey)
        if p.get('puff'):       # a knot of tight curls on the back of the crown
            x,y,z,ra=p['puff']; n=9000; d=unit(rng.normal(0,1,(n,3))); a=unit(np.cross(d,unit(rng.normal(0,1,(n,3))))); b_=np.cross(d,a); t=np.linspace(0,1,14)[None,:,None]; q=rng.uniform(.020,.034,(n,1,1)); ph=rng.uniform(0,6.28,(n,1,1))
            c=d[:,None]*(ra*rng.uniform(.72,1.,(n,1,1))*(1+.10*noise3(d*2,1.,9)[:,None,None])); X=np.array([x,y,z])+(c+a[:,None]*(q*np.cos(ph+t*15)+.06*(t-.5))+d[:,None]*q*np.sin(ph+t*15)+b_[:,None]*(t-.5)*.07)*np.array([1,.9,.8])
            put(tf(X),np.zeros(n,bool),.0017); blobby('knot',[x,y,z],(ra*.80,ra*.72,ra*.64),1.,hard('bunm',col,.9),tf=lambda P:move(tf(P))); return
        blobby('bun',p.get('bunat',[0,2.0,.1]),(.34,.26,.32),.9,hard('bunm',col,.5),tf=lambda P:move(tf(P))); return
    r=surf.sample(rng,p.get('nhair',42000),D); P,n,*_=surf.at(r); top=smooth(P[:,2],z0,z0+.5); edge=D(r[1][:,0]*0+surf.uv[r[0]].mean(1)[:,0],surf.uv[r[0]].mean(1)[:,1],P,n)
    if st=='swept':
        L=(.15+.42*top)*rng.uniform(.6,1.12,len(P))*(.45+.55*edge)
        def f(q,nn): t=smooth(q[:,2],.35,.85)[:,None]; return unit(np.array([p.get('sweep',.16),1,.15])*t+np.array([0,.75,-.8])*(1-t))
        X=grow(surf,r,rng,L,f,k=11,lift=.9,rough=.20,clump=30,pull=.45,offs=.02+.11*top*rng.random(len(P))**.7)
    else:   # cut short all over
        ln=p.get('cut',(.05,.14)); L=(ln[0]+(ln[1]-ln[0])*top)*rng.uniform(.6,1.15,len(P))*(.5+.5*edge)
        def f(q,nn): t=smooth(q[:,2],.3,.9)[:,None]; return unit(np.array([.25,-.5,.1])*t+np.array([0,.45,-1])*(1-t))
        X=grow(surf,r,rng,L,f,k=6,lift=p.get('lift',1.3),stiff=.8,rough=.30,clump=12,pull=.3,offs=.01+L*.5,curl=p.get('curl',0))
    put(X,rng.random(len(X))<grey+p.get('temples',0)*(1-top)*smooth(P[:,1],1.3,.5))
def portraits(name,res,spp,rows=(0,1,2),looks=(0,1,2,3)):
    """takes all the pictures of somebody into the working folder; returns for each the part that was taken (left, top, right, bottom, from 0 to 1) or nothing for
    the whole. The clothes are made once. Hair and helmet are made once for each row."""
    p=dict(PEOPLE[name],name=name); setup(res,spp); maps,W=skin(name,p); top,bot=p['frame']; h=top-bot; boxes={}
    o,V0,s0=head(p,LOOKS[0],maps,W); bpy.data.objects.remove(o); OUTFITS[p['wears']](p,V0); lights(p); camera(p); always=set(bpy.data.objects)
    def rng(k): return np.random.default_rng([p['seed'],k])
    def clear(keep):
        for o in set(bpy.data.objects)-keep: bpy.data.objects.remove(o)
        bpy.data.orphans_purge(do_recursive=True)
    for row in rows:
        clear(always); q=turned(p,row); still=None
        if row: o,V,still=head(q,LOOKS[0],maps,W,V0); bpy.data.objects.remove(o); still.rest=s0
        else: still=s0
        if p.get('hat')!='helmet': scalp(p,s0,rng(1),onwards(p,q) if row else lambda X:X)
        if p.get('hat'): HATS[p['hat']](q,None,still,rng(2))
        kept=set(bpy.data.objects)
        for look in looks:
            clear(kept); o,V,surf=head(q,LOOKS[look],maps,W,V0); box=None
            if row or look: surf.rest=s0
            if look:
                surf.still=still; d=np.linalg.norm(surf.v-still.v,axis=1)>.0025; m=surf.v[d]
                box=((m[:,0].min()-p.get('pan',0))/h+.5-.04,(top-m[:,2].max())/h-.04,(m[:,0].max()-p.get('pan',0))/h+.5+.04,(top-m[:,2].min())/h+.05)
            elif row: box=(-1,-1,2,(top+1.98)/h)      # the shoulders are the ones of the first row
            b=eyes(q,V); lashes(q,V,surf,rng(3),b); brows(q,surf,rng(4)); beard(q,surf,rng(5)); fuzz(q,surf,rng(6)); mouth(q,V)
            if p.get('hat')=='helmet': chinstrap(q,V,surf)
            s=bpy.context.scene; R=s.render; R.filepath=f'{WORK}/{name}_{row}{look}.png'; R.use_border=bool(box); R.use_crop_to_border=False
            if box: R.border_min_x,R.border_max_x=max(0,box[0]),min(1,box[2]); R.border_min_y,R.border_max_y=max(0,1-box[3]),min(1,1-box[1])
            bpy.ops.render.render(write_still=True); boxes[f'{row}{look}']=box
    return boxes
def load(f):
    """the picture on black, from 0 to 1"""
    a=bpy.data.images.load(f,check_existing=False); a.colorspace_settings.name='Non-Color'; w,h=a.size; q=np.empty(w*h*4,np.float32); a.pixels.foreach_get(q); q=q.reshape(h,w,4)[::-1]; return q[...,:3]*q[...,3:]
def finish(name,boxes,size):
    """puts them together: three rows of four. Where only a part was taken the rest is from the row's first picture, and that one's shoulders are the first row's"""
    first=load(f'{WORK}/{name}_00.png'); res=len(first); yy,xx=(np.mgrid[0:res,0:res]+.5)/res; rows=[]
    for row in range(len(ROWS)):
        out=[]; base=first
        for look in range(len(LOOKS)):
            a=load(f'{WORK}/{name}_{row}{look}.png'); b=boxes[f'{row}{look}']
            if b: m=smooth(np.minimum(np.minimum(xx-b[0],b[2]-xx),np.minimum(yy-b[1],b[3]-yy)),.004,.035)[...,None]; a=base*(1-m)+a*m
            if not look: base=a
            a=a*(smooth(np.minimum(xx,1-xx),.0,.06)*smooth(1-yy,.0,.05))[...,None]
            im=np.stack([np.asarray(Image.fromarray(a[...,c].astype(np.float32)).resize((size,size),Image.LANCZOS)) for c in range(3)],-1); bl=ndi.gaussian_filter(im,(1.,1.,0)); im=np.clip(im+.18*(im-bl),0,1); im[im<.008]=0; out.append(im)
        rows.append(np.concatenate(out,1))
    return np.concatenate(rows,0)


def main():
    draft = "draft" in FLAGS
    size, samples = (384, 20) if draft else (576, 26)
    size, samples = int(FLAGS.get("size") or size), int(FLAGS.get("samples") or samples)
    rows = [int(a) for a in FLAGS.get("rows") or "012"]
    looks = [int(a) for a in FLAGS.get("looks") or "0123"]
    os.makedirs(WORK, exist_ok=True)
    for name in [n for a in ARGS or [""] for n in PEOPLE if n.startswith(a)]:
        began, notes = time.time(), os.path.join(WORK, f"{name}.json")
        if "join" not in FLAGS:
            boxes = portraits(name, size, samples, rows, looks)
            if len(boxes) < len(ROWS) * len(LOOKS):
                print(f"{name}: {time.time() - began:.0f} s, only {' '.join(boxes)}, in {WORK}", flush=True)
                continue
            json.dump(boxes, open(notes, "w"), default=float)
        out = os.path.join(WORK if draft else OUT, f"Face_{name}.jpg")
        picture = (finish(name, json.load(open(notes)), SIZE) * 255 + 0.5).astype(np.uint8)
        for quality in range(int(FLAGS.get("quality") or 90), 74, -1):      # as good as it can be and still small: the download is nearly full
            Image.fromarray(picture).save(out, quality=quality, subsampling=0, optimize=True)
            if os.path.getsize(out) < 295 * 1024:
                break
        print(f"{name}: {os.path.getsize(out) // 1024} KB at quality {quality}, {time.time() - began:.0f} s, {out}", flush=True)


if __name__ == "__main__":
    main()
