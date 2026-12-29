"""The faces of our heroes: the numbers for `head.Head`, and what lies on their skin."""
import ears
import head

# Where her blood shows, see `show.flushed`: cheeks, the tip of the nose, the ears
FLUSH = (((.212, -.22, .325), (.130, .20, .070), (214, 104, 78), .50), ((0, -.36, .285), (.060, .10, .045), (208, 108, 80), .40),
         (tuple(ears.place(.075, .010, 0, fine=1)), (.105, .125, .190), (212, 108, 80), .42))

FACES = dict(
    taper=dict(head.HER, outline='her', fine=1.0, planes=True, turn_out=8, front=1.0, veil=.655,
               eye=(.166, -.207, .428), eye_scale=1.12, iris=.68, pupil=.46, slant=.02, open_up=.58, open_down=.38, flat=.65, lid=.015, lashes=1.48,
               cheek_up=.018, bone=-.012, jaw=.011, full=.007, chin_out=-.025, round=1.0,
               lips=.80, line=.24, mouth_wide=.095, smile=.020, smirk=.012, bend=3.2, nose_high=.78, spark=True, flush=FLUSH, ears=(1,),  # the other one lies under her long hair
               brow_lift=(.024, -.002), brow_gap=(.60, .69), brows=((.056, .572, .011), (.130, .602, .021), (.218, .602, .016), (.292, .560, .003))))

# What a face does, as changes to its numbers. `rest` is what one sees most of the time: warm and awake
FEELINGS = dict(
    rest={},
    half=dict(shut=.46, brow_add=((-.004,) * 4,) * 2),
    shut=dict(shut=1.0, brow_add=((-.010,) * 4,) * 2),
    glad=dict(shut=1.0, meet=.34, slant=-.02, brow_add=((.014, .022, .020, .010),) * 2, smile=.046, smirk=.010, bend=2.3, mouth_wide=.140, mouth_up=.016, lips=.56, gape=(.010, .086, 2.6, .30)),
    wide=dict(open_up=.655, open_down=.45, iris=.60, pupil=.36, brow_add=((.026, .036, .034, .018),) * 2, smile=0, smirk=0, mouth_wide=.062, mouth_up=.008, lips=.60, gape=(.030, .062, 2.0, 0)),
    tiny=dict(open_up=.68, open_down=.50, iris=.34, pupil=.50, brow_add=((.040, .036, .018, -.006),) * 2, smile=-.020, smirk=.004, bend=2.0, wave=.016, mouth_wide=.128, mouth_up=.014, lips=.50, gape=(.020, .030, 3.4, 1)),
    firm=dict(open_up=.44, open_down=.30, slant=.10, brow_add=((-.050, -.030, -.004, .010),) * 2, smile=.010, smirk=.018, bend=2.0, mouth_wide=.132, mouth_up=.004, lips=.60, gape=(.032, .040, 4.0, 1)),
    shout=dict(open_up=.44, open_down=.30, slant=.10, brow_add=((-.050, -.030, -.004, .010),) * 2, smile=-.004, smirk=.012, bend=2.0, mouth_wide=.108, mouth_up=.014, lips=.56, gape=(.034, .070, 3.0, .24)),
    hurt=dict(shut=1.0, meet=-.06, slant=-.34, brow_add=((.026, -.004, -.034, -.050),) * 2, smile=-.052, smirk=.006, bend=2.0, mouth_wide=.122, mouth_up=.022, lips=.60, gape=(.028, .034, 3.4, 1)),
    squint=dict(shut=.34, open_down=.24, brow_add=((-.040, -.030, -.014, -.004),) * 2, smile=.004, smirk=.026, bend=2.4, mouth_wide=.104, lips=.70),
    raised=dict(open_up=.61, open_down=.40, brow_add=((.034, .052, .048, .024),) * 2, smile=-.004, smirk=.004, bend=2.0, mouth_wide=.084, tongue=(.05, .72)),
    strain=dict(shut=.30, brow_add=((-.036, -.022, -.004, .004), (-.040, -.026, -.006, .002)), smile=-.020, smirk=.012, bend=2.0, wave=.007, mouth_wide=.090, mouth_up=.008, lips=.52, line=.5),
    worry=dict(open_up=.60, open_down=.36, slant=-.06, brow_add=((.026, .018, -.004, -.020),) * 2, smile=-.026, smirk=.004, bend=2.0, mouth_wide=.070, mouth_up=.010, lips=.60, gape=(.006, .034, 2.0, 0)))
# To the side: she looks past us, or where she goes. She is turned over at the end, so what is her left then is her right here
FEELINGS.update(left=dict(gaze=(-.42, .02)), right=dict(gaze=(.42, .02)))

# What the game has of each face (light model: <hero>_light.py, choice: engine/view/hero_face.cpp), and the feeling that it is made of. Each eye with its brow is chosen by itself: two that do
# not agree are what makes a face funny
EYES = dict(open='rest', left='left', right='right', half='half', shut='shut', glad='glad', wide='wide', tiny='tiny', firm='firm', hurt='hurt', worried='worry', squint='squint', raised='raised')
MOUTHS = dict(smile='rest', grin='glad', oh='wide', teeth='firm', shout='shout', pressed='strain', small='worry', pain='hurt', smirk='squint', tongue='raised', fright='tiny')


def taper_marks(face):
    """The burn beside her left eye, two marks of sparks below it, and the two facets of the nose."""
    return face.marks([[(.300, .425, .003), (.302, .398, .011), (.290, .368, .017), (.268, .348, .010), (.238, .334, .002)], [(.236, .306, .007), (.250, .302, .007)], [(.194, .286, .005), (.206, .284, .005)]], 'scar') \
        + face.marks([[(.021, .347, .001), (.020, .311, .005), (.022, .282, .010), (.016, .257, .009)]], 'shade') \
        + face.marks([[(-.009, .304, .001), (-.009, .282, .006), (-.010, .275, .002)]], 'sheen')


MARKS = dict(taper=taper_marks)
