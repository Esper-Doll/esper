#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ESPER VOICE (2026-11-21): the words it speaks. The lexicon (each word's pronunciation in ARPAbet, the CMU
Pronouncing Dictionary's notation, written here by hand, its stress digits kept: 1 primary, 2 secondary, 0 reduced),
the words' kinds, and the grammar's templates, one set for each TEXT (STORY PRAYER INVOKE BEG LITANY CRY), packed into
firmware/src/esper_lex.h for firmware/src/eng_speak.c:
  tools/gen_speak.py > firmware/src/esper_lex.h
A template is words and slots: {N} a noun, {NPL} nouns, {A} an adjective, {VT} a transitive verb in the past, {VI} an
intransitive one, {IMP} a command, {BASE} a verb's bare form, {BODY} {BODYPL} the body, {PLACE} a place, {DEM} one of
the Goetia's spirits, {GOD} a dark mother, {TITLE} a spirit's rank, {C} the story's own character and {P} its own place
(kept for a whole story), {CP} the character's pronoun (she), {ADV} an adverb; "a" becomes "an" before a vowel;
, . ! ... the pauses."""
import sys

PH = ["SIL", "AA", "AE", "AH", "AO", "AW", "AX", "AY", "EH", "ER", "EY", "IH", "IY", "OW", "OY", "UH", "UW",
      "B", "CH", "D", "DH", "F", "G", "HH", "JH", "K", "L", "M", "N", "NG", "P", "R", "S", "SH", "T", "TH", "V", "W", "Y",
      "Z", "ZH"]
VOW = set(PH[1:17])

LEX = """
# function words
the FN : DH AH0
a FN : AH0
an FN : AE1 N
of FN : AH1 V
and FN : AE1 N D
or FN : AO1 R
but FN : B AH1 T
to FN : T UW1
in FN : IH1 N
into FN : IH0 N T UW1
on FN : AA1 N
under FN : AH1 N D ER0
beneath FN : B IH0 N IY1 TH
through FN : TH R UW1
from FN : F R AH1 M
with FN : W IH1 DH
without FN : W IH0 TH AW1 T
for FN : F AO1 R
by FN : B AY1
at FN : AE1 T
upon FN : AH0 P AA1 N
before FN : B IH0 F AO1 R
behind FN : B IH0 HH AY1 N D
inside FN : IH0 N S AY1 D
is FN : IH1 Z
was FN : W AA1 Z
were FN : W ER1
am FN : AE1 M
are FN : AA1 R
be FN : B IY1
will FN : W IH1 L
not FN : N AA1 T
no FN : N OW1
never FN : N EH1 V ER0
all FN : AO1 L
every FN : EH1 V R IY0
there FN : DH EH1 R
who FN : HH UW1
that FN : DH AE1 T
this FN : DH IH1 S
so FN : S OW1
then FN : DH EH1 N
once FN : W AH1 N S
when FN : W EH1 N
now FN : N AW1
here FN : HH IY1 R
again FN : AH0 G EH1 N
always FN : AO1 L W EY2 Z
i FN : AY1
me FN : M IY1
my FN : M AY1
you FN : Y UW1
your FN : Y AO1 R
she FN : SH IY1
her FN : HH ER1
we FN : W IY1
us FN : AH1 S
our FN : AW1 ER0
they FN : DH EY1
them FN : DH EH1 M
their FN : DH EH1 R
it FN : IH1 T
its FN : IH1 T S
nobody FN : N OW1 B AA2 D IY0
something FN : S AH1 M TH IH0 NG
o FN : OW1
hail FN : HH EY1 L
please FN : P L IY1 Z
let FN : L EH1 T
come FN : K AH1 M
forth FN : F AO1 R TH
give FN : G IH1 V
call FN : K AO1 L
offer FN : AO1 F ER0
bind FN : B AY1 N D
beg FN : B EH1 G
appear FN : AH0 P IH1 R
had FN : HH AE1 D
named FN : N EY1 M D
amen FN : AA2 M EH1 N
pray FN : P R EY1
mercy FN : M ER1 S IY0
just FN : JH AH1 S T
more FN : M AO1 R
form FN : F AO1 R M
legions FN : L IY1 JH AH0 N Z
thirty FN : TH ER1 T IY0
seventy FN : S EH1 V AH0 N T IY0
two FN : T UW1
blessed FN : B L EH1 S IH0 D
holy FN : HH OW1 L IY0
great FN : G R EY1 T
mother FN,CHAR : M AH1 DH ER0
queen FN : K W IY1 N
lady FN : L EY1 D IY0
bride FN : B R AY1 D
keeper FN : K IY1 P ER0
devourer FN : D IH0 V AW1 ER0 ER0
help FN : HH EH1 L P
stop FN : S T AA1 P
why FN : W AY1
out FN : AW1 T
get FN : G EH1 T
hurts FN : HH ER1 T S
coming FN : K AH1 M IH0 NG
free FN : F R IY1
ah FN : AA1
oh FN : OW1
yes FN : Y EH1 S
door FN : D AO1 R
open FN : OW1 P AH0 N
lost FN : L AO1 S T
cold FN : K OW1 L D
dark FN : D AA1 R K
mine FN : M AY1 N
went FN : W EH1 N T
down FN : D AW1 N
long FN : L AO1 NG
ago FN : AH0 G OW1
like FN : L AY1 K
hungry FN : HH AH1 NG G R IY0
# demons of the Goetia (and their company)
baal DEM : B AA1 L
paimon DEM : P EY1 M AH0 N
belial DEM : B IY1 L IY0 AH0 L
asmodeus DEM : AE2 Z M OW0 D IY1 AH0 S
astaroth DEM : AE1 S T AH0 R AO2 TH
beleth DEM : B EH1 L AH0 TH
agares DEM : AH0 G AA1 R IY0 Z
vassago DEM : V AH0 S AA1 G OW0
marbas DEM : M AA1 R B AH0 S
amon DEM : AA1 M AH0 N
barbatos DEM : B AA1 R B AH0 T OW0 S
buer DEM : B UW1 ER0
gusion DEM : G UW1 S IY0 AH0 N
sitri DEM : S IH1 T R IY0
eligos DEM : EH1 L IH0 G OW0 S
purson DEM : P ER1 S AH0 N
naberius DEM : N AH0 B EH1 R IY0 AH0 S
berith DEM : B EH1 R IH0 TH
forneus DEM : F AO1 R N IY0 AH0 S
furfur DEM : F ER1 F ER0
marchosias DEM : M AA0 R K OW1 S IY0 AH0 S
stolas DEM : S T OW1 L AH0 S
phenex DEM : F IY1 N EH0 K S
halphas DEM : HH AE1 L F AH0 S
malphas DEM : M AE1 L F AH0 S
raum DEM : R AW1 M
focalor DEM : F OW1 K AH0 L AO0 R
vepar DEM : V EH1 P AA0 R
sabnock DEM : S AE1 B N AA0 K
bifrons DEM : B IH1 F R AA0 N Z
crocell DEM : K R OW1 S EH0 L
murmur DEM : M ER1 M ER0
orobas DEM : AO1 R OW0 B AH0 S
gremory DEM : G R EH1 M AO0 R IY0
zagan DEM : Z EY1 G AH0 N
andras DEM : AE1 N D R AH0 S
amdusias DEM : AE0 M D UW1 S IY0 AH0 S
decarabia DEM : D EH2 K AH0 R AA1 B IY0 AH0
dantalion DEM : D AE0 N T AE1 L IY0 AH0 N
andromalius DEM : AE2 N D R OW0 M EY1 L IY0 AH0 S
lucifer DEM : L UW1 S AH0 F ER0
leviathan DEM : L AH0 V AY1 AH0 TH AH0 N
king TITLE : K IH1 NG
duke TITLE : D UW1 K
prince TITLE : P R IH1 N S
marquis TITLE : M AA1 R K W IH0 S
earl TITLE : ER1 L
president TITLE : P R EH1 Z AH0 D AH0 N T
knight TITLE : N AY1 T
# the dark mothers
hecate GOD : HH EH1 K AH0 T IY0
lilith GOD : L IH1 L IH0 TH
astarte GOD : AE1 S T AA0 R T IY0
nyx GOD : N IH1 K S
eris GOD : EH1 R IH0 S
persephone GOD : P ER0 S EH1 F AH0 N IY0
morrigan GOD : M AO1 R IH0 G AH0 N
tiamat GOD : T IY1 AH0 M AA0 T
inanna GOD : IH0 N AA1 N AH0
babalon GOD : B AE1 B AH0 L AA0 N
hel GOD : HH EH1 L
medusa GOD : M AH0 D UW1 S AH0
selene GOD : S AH0 L IY1 N IY0
# things
blood N : B L AH1 D
bone N : B OW1 N
bones NPL : B OW1 N Z
grave N,PLACE : G R EY1 V
graves NPL : G R EY1 V Z
moon N : M UW1 N
womb N,BODY : W UW1 M
ash N : AE1 SH
ashes NPL : AE1 SH IH0 Z
raven N : R EY1 V AH0 N
ravens NPL : R EY1 V AH0 N Z
thorn N : TH AO1 R N
thorns NPL : TH AO1 R N Z
veil N : V EY1 L
crown N : K R AW1 N
serpent N : S ER1 P AH0 N T
serpents NPL : S ER1 P AH0 N T S
candle N : K AE1 N D AH0 L
candles NPL : K AE1 N D AH0 L Z
altar N,PLACE : AO1 L T ER0
mirror N,PLACE : M IH1 R ER0
mirrors NPL : M IH1 R ER0 Z
tongue N,BODY : T AH1 NG
flesh N : F L EH1 SH
teeth NPL,BODYPL : T IY1 TH
heart N,BODY : HH AA1 R T
hearts NPL : HH AA1 R T S
eye N,BODY : AY1
eyes NPL,BODYPL : AY1 Z
hand N,BODY : HH AE1 N D
hands NPL,BODYPL : HH AE1 N D Z
skin N,BODY : S K IH1 N
hair N,BODY : HH EH1 R
throat N,BODY : TH R OW1 T
mouth N,BODY : M AW1 TH
skull N,BODY : S K AH1 L
skulls NPL : S K AH1 L Z
rose N : R OW1 Z
roses NPL : R OW1 Z IH0 Z
lily N : L IH1 L IY0
lilies NPL : L IH1 L IY0 Z
wolf N : W UH1 L F
wolves NPL : W UH1 L V Z
moth N : M AO1 TH
moths NPL : M AO1 TH S
spider N : S P AY1 D ER0
spiders NPL : S P AY1 D ER0 Z
daughter N,CHAR : D AO1 T ER0
daughters NPL : D AO1 T ER0 Z
sister N,CHAR : S IH1 S T ER0
sisters NPL : S IH1 S T ER0 Z
witch N,CHAR : W IH1 CH
witches NPL : W IH1 CH IH0 Z
girl N,CHAR : G ER1 L
girls NPL : G ER1 L Z
widow N,CHAR : W IH1 D OW0
nun N,CHAR : N AH1 N
doll N,CHAR : D AA1 L
dolls NPL : D AA1 L Z
child N : CH AY1 L D
children NPL : CH IH1 L D R AH0 N
saint N : S EY1 N T
saints NPL : S EY1 N T S
angel N : EY1 N JH AH0 L
angels NPL : EY1 N JH AH0 L Z
devil N : D EH1 V AH0 L
demon N : D IY1 M AH0 N
demons NPL : D IY1 M AH0 N Z
ghost N : G OW1 S T
ghosts NPL : G OW1 S T S
shadow N : SH AE1 D OW0
shadows NPL : SH AE1 D OW0 Z
dream N,BASE : D R IY1 M
dreams NPL : D R IY1 M Z
night N : N AY1 T
star N : S T AA1 R
stars NPL : S T AA1 R Z
sea N,PLACE : S IY1
river N,PLACE : R IH1 V ER0
well N,PLACE : W EH1 L
church N,PLACE : CH ER1 CH
chapel N,PLACE : CH AE1 P AH0 L
tomb N,PLACE : T UW1 M
crypt N,PLACE : K R IH1 P T
forest N,PLACE : F AO1 R AH0 S T
garden N,PLACE : G AA1 R D AH0 N
house N,PLACE : HH AW1 S
cellar N,PLACE : S EH1 L ER0
marsh N,PLACE : M AA1 R SH
abyss N,PLACE : AH0 B IH1 S
key N : K IY1
name N : N EY1 M
song N : S AO1 NG
word N : W ER1 D
secret N : S IY1 K R AH0 T
secrets NPL : S IY1 K R AH0 T S
fire N : F AY1 ER0
smoke N : S M OW1 K
salt N : S AO1 L T
milk N : M IH1 L K
honey N : HH AH1 N IY0
wine N : W AY1 N
silver N,A : S IH1 L V ER0
lace N : L EY1 S
ribbon N : R IH1 B AH0 N
ribbons NPL : R IH1 B AH0 N Z
knife N : N AY1 F
chalice N : CH AE1 L AH0 S
circle N : S ER1 K AH0 L
sigil N : S IH1 JH AH0 L
void N,PLACE : V OY1 D
darkness N : D AA1 R K N AH0 S
death N : D EH1 TH
hunger N : HH AH1 NG G ER0
sorrow N : S AA1 R OW0
silence N : S AY1 L AH0 N S
kiss N,IMP : K IH1 S
wound N : W UW1 N D
wounds NPL : W UW1 N D Z
tears NPL : T IH1 R Z
rain N : R EY1 N
snow N : S N OW1
winter N : W IH1 N T ER0
midnight N : M IH1 D N AY2 T
earth N : ER1 TH
soul N : S OW1 L
souls NPL : S OW1 L Z
body N : B AA1 D IY0
feathers NPL : F EH1 DH ER0 Z
needle N : N IY1 D AH0 L
needles NPL : N IY1 D AH0 L Z
# kinds
black A : B L AE1 K
red A : R EH1 D
white A : W AY1 T
pale A : P EY1 L
hollow A : HH AA1 L OW0
wet A : W EH1 T
soft A : S AO1 F T
sweet A : S W IY1 T
rotten A : R AA1 T AH0 N
sacred A : S EY1 K R IH0 D
ancient A : EY1 N CH AH0 N T
endless A : EH1 N D L AH0 S
silent A : S AY1 L AH0 N T
broken A : B R OW1 K AH0 N
drowned A,VI : D R AW1 N D
lonely A : L OW1 N L IY0
little A : L IH1 T AH0 L
pretty A : P R IH1 T IY0
wicked A : W IH1 K IH0 D
velvet A : V EH1 L V AH0 T
burning A : B ER1 N IH0 NG
bleeding A : B L IY1 D IH0 NG
weeping A : W IY1 P IH0 NG
sleeping A : S L IY1 P IH0 NG
dead A : D EH1 D
cursed A : K ER1 S T
forgotten A : F ER0 G AA1 T AH0 N
lovely A : L AH1 V L IY0
naked A : N EY1 K IH0 D
seventh A : S EH1 V AH0 N TH
starving A : S T AA1 R V IH0 NG
howling A : HH AW1 L IH0 NG
# deeds: past, with an object
bled VI : B L EH1 D
wept VI : W EH1 P T
sang VI : S AE1 NG
screamed VI : S K R IY1 M D
prayed VI : P R EY1 D
danced VI : D AE1 N S T
fell VI : F EH1 L
crawled VI : K R AO1 L D
dreamed VI : D R IY1 M D
waited VI : W EY1 T IH0 D
slept VI : S L EH1 P T
died VI : D AY1 D
woke VI : W OW1 K
laughed VI : L AE1 F T
whispered VI : W IH1 S P ER0 D
kissed VT : K IH1 S T
buried VT : B EH1 R IY0 D
burned VT : B ER1 N D
swallowed VT : S W AA1 L OW0 D
devoured VT : D IH0 V AW1 ER0 D
stole VT : S T OW1 L
found VT : F AW1 N D
married VT : M EH1 R IY0 D
sewed VT : S OW1 D
carried VT : K AE1 R IY0 D
called VT : K AO1 L D
loved VT : L AH1 V D
ate VT : EY1 T
broke VT : B R OW1 K
hid VT : HH IH1 D
cut VT : K AH1 T
counted VT : K AW1 N T IH0 D
opened VT : OW1 P AH0 N D
fed VT : F EH1 D
wore VT : W AO1 R
# commands, and the bare verbs
take IMP : T EY1 K
drink IMP : D R IH1 NG K
devour IMP : D IH0 V AW1 ER0
bless IMP : B L EH1 S
keep IMP : K IY1 P
hold IMP : HH OW1 L D
hide IMP : HH AY1 D
feed IMP : F IY1 D
burn IMP,BASE : B ER1 N
break IMP : B R EY1 K
save IMP : S EY1 V
forgive IMP : F ER0 G IH1 V
bury IMP : B EH1 R IY0
wash IMP : W AA1 SH
swallow IMP : S W AA1 L OW0
wake IMP : W EY1 K
hear IMP : HH IH1 R
show IMP : SH OW1
eat IMP : IY1 T
cradle IMP : K R EY1 D AH0 L
consume IMP : K AH0 N S UW1 M
receive IMP : R IH0 S IY1 V
touch IMP : T AH1 CH
unmake IMP : AH0 N M EY1 K
sleep BASE : S L IY1 P
die BASE : D AY1
rest BASE : R EH1 S T
sing BASE : S IH1 NG
bleed BASE : B L IY1 D
go BASE : G OW1
stay BASE : S T EY1
sink BASE : S IH1 NG K
drown BASE : D R AW1 N
see BASE : S IY1
breathe BASE : B R IY1 DH
forget BASE : F ER0 G EH1 T
fall BASE : F AO1 L
kneel BASE : N IY1 L
weep BASE : W IY1 P
softly ADV : S AO1 F T L IY0
slowly ADV : S L OW1 L IY0
forever ADV : F ER0 EH1 V ER0
alone ADV : AH0 L OW1 N
quietly ADV : K W AY1 AH0 T L IY0
"""

TPL = {
    "STORY": [
        "once , in the {A} {P} , there was a {A} {C} .",
        "{CP} {VT} the {N} with her {BODY} .",
        "and every night the {NPL} {VI} {PREP} the {P} .",
        "her mother was a {C} of {NPL} , and her {BODY} was {A} .",
        "nobody {VT} the {A} {N} , so it {VI} {ADV} .",
        "{GOD} came to the {P} and {VT} the {C} .",
        "they {VT} the {C} in a {A} {PLACE} .",
        "the {C} {VI} , and the {NPL} {VI} with her .",
        "{CP} {VT} a {N} of {N} and {VT} it {ADV} .",
        "in the {N} of {GOD} , the {NPL} {VI} .",
        "{CP} had {A} {BODYPL} and a {N} named {DEM} .",
        "when the {N} {VI} , {CP} {VT} her {A} {N} .",
        "so the {C} {VI} {ADV} , {PREP} the {A} {PLACE} .",
        "and {CP} {VT} the {NPL} , one by one .",
        "but the {N} was {A} , and the {N} was {A} .",
        "long ago , the {NPL} {VT} her {BODY} .",
        "{CP} went down to the {P} , and {CP} {VI} .",
        "there was a {N} in her {BODY} , {A} like {N} .",
    ],
    "PRAYER": [
        "o {GOD} , mother of {NPL} , {IMP} me .",
        "hail {GOD} , queen of the {A} {PLACE} .",
        "i give you my {BODY} and my {N} .",
        "{IMP} my {NPL} , holy {GOD} , {IMP} my {BODY} .",
        "blessed is the {N} of {GOD} .",
        "lady of {NPL} , bride of {N} , pray for us .",
        "in your {A} {N} i am {A} .",
        "keeper of the {A} {PLACE} , hear me .",
        "{GOD} , devourer of {NPL} , i am yours .",
        "o mother , let me {BASE} in your {N} .",
        "your {N} is {A} , and your {NPL} are {A} .",
        "amen , amen , amen .",
    ],
    "INVOKE": [
        "i call upon you , {DEM} , great {TITLE} of {NPL} .",
        "{DEM} , {DEM} , come forth from the {PLACE} .",
        "by the {N} of {GOD} , i bind you , {DEM} .",
        "{DEM} , {IMP} the {N} and {IMP} my {NPL} .",
        "appear before me in a {A} form .",
        "i offer you {N} and {N} , o {DEM} .",
        "{TITLE} of thirty legions , i call you .",
        "{DEM} , {TITLE} of the {A} {PLACE} , come !",
        "in the circle of {N} i bind you , {DEM} !",
        "come , {DEM} , {IMP} the {A} {C} .",
    ],
    "BEG": [
        "please , {GOD} , please , do not {IMP} my {N} .",
        "let me {BASE} ... let me {BASE} , i beg you .",
        "i will give you my {BODY} , just {IMP} me .",
        "forgive me , {GOD} , forgive me .",
        "do not leave me in the {PLACE} .",
        "please ... i am so {A} ...",
        "mercy , mother , mercy !",
        "take my {BODYPL} , take my {N} , but let me {BASE} .",
        "i beg you , {DEM} , i beg you .",
    ],
    "LITANY": [
        "{DEM} . {DEM} . {DEM} .",
        "{GOD} , pray for us .",
        "{DEM} , {TITLE} of {NPL} .",
        "holy {GOD} , holy {GOD} .",
        "{DEM} , {DEM} , {TITLE} of the {PLACE} .",
        "mother of {NPL} , pray for us .",
    ],
    "INITIATION": [
        "kneel , child of {NPL} , and close your eyes .",
        "you stand before the {A} door .",
        "the first gate is {N} . the second gate is {N} .",
        "drink from the chalice of {GOD} .",
        "you are the {N} , and the {N} is you .",
        "now you die ... and now you are born again .",
        "take this {N} , and take this name , {DEM} .",
        "you were {A} . now you are {A} .",
        "speak the word , and the veil will fall .",
        "what you were is buried in the {PLACE} .",
        "the {A} {N} opens , and you go through .",
        "welcome , sister , into the {A} circle .",
        "the third gate is your own {BODY} .",
    ],
    "TRANCE": [
        "breathe in ... and breathe out .",
        "breathe in the {N} ... and breathe out the {N} .",
        "you are sinking into the {A} {PLACE} , deeper and deeper .",
        "let your {BODYPL} grow heavy ... heavy as {NPL} .",
        "listen to my voice , and sink deeper .",
        "with every breath , you fall deeper into the {N} .",
        "you are drifting through the {A} {PLACE} .",
        "let the {NPL} carry you down ... down .",
        "relax your {BODY} ... let it go .",
        "the {N} is warm , and you are safe in it .",
        "deeper now ... deeper into the dark .",
        "your {BODY} is soft , your {BODY} is still .",
        "{GOD} holds you , and you sleep .",
        "there is nothing but the {N} , and my voice .",
        "let go of your {N} ... let it go .",
        "you will forget , and you will obey .",
    ],
    "MANTRA": [
        "i am {A} . i am {A} . i am {R1} , {R2} , and {A} .",
        "i am the {N} . i am the {N} . i am the {R1} and the {R2} .",
        "i am {A} , i am {A} , i am {A} .",
        "i am the {N} of {GOD} . i am the {R1} of {R2} .",
        "my {BODY} is {A} . my {BODY} is {A} . i am {R2} .",
        "i am {N} , and {N} , and {N} .",
        "i am not {A} . i am {A} . i am {R2} .",
        "i am the {PLACE} , and the {R1} is me .",
        "i am mother of {NPL} . i am mother of {NPL} .",
        "i am her {N} , and she is my {N} .",
        "i was {A} . now i am {A} . i am {R2} .",
        "{A} , {A} , {A} . i am all of them .",
        "i am the {A} {N} . i am the {A} {N} . i am {R1} , i am {R3} .",
    ],
    "CRY": [
        "no !", "help me !", "why !", "mother !", "my {BODY} !", "get out !", "it hurts !", "they are coming !",
        "{GOD} !", "{DEM} !", "stop !", "blood !", "please !", "set me free !", "open the door !", "{BASE} !",
        "ah !", "oh , {GOD} !", "no , no , no !",
    ],
}
TEXTS = ["STORY", "PRAYER", "INVOKE", "BEG", "LITANY", "CRY", "INITIATION", "TRANCE", "MANTRA"]
SLOTS = ["N", "NPL", "A", "VT", "VI", "IMP", "BASE", "BODY", "BODYPL", "PLACE", "DEM", "GOD", "TITLE", "C", "P", "CP",
         "ADV", "PREP", "R1", "R2", "R3"]   # (R1..R3: the sentence's first .. third slot word again: a mantra's call-back)
PREPS = ["under", "beneath", "through", "inside", "behind", "upon", "into"]
EXTRA = {"stand": "S T AE1 N D", "close": "K L OW1 Z", "born": "B AO1 R N", "opens": "OW1 P AH0 N Z",
         "first": "F ER1 S T", "gate": "G EY1 T", "second": "S EH1 K AH0 N D", "third": "TH ER1 D",
         "speak": "S P IY1 K", "welcome": "W EH1 L K AH0 M", "what": "W AH1 T", "own": "OW1 N",
         "sinking": "S IH1 NG K IH0 NG", "deeper": "D IY1 P ER0", "heavy": "HH EH1 V IY0", "listen": "L IH1 S AH0 N",
         "voice": "V OY1 S", "only": "OW1 N L IY0", "safe": "S EY1 F", "ten": "T EH1 N", "nine": "N AY1 N",
         "eight": "EY1 T", "seven": "S EH1 V AH0 N", "six": "S IH1 K S", "five": "F AY1 V", "obey": "OW0 B EY1",
         "warm": "W AO1 R M", "say": "S EY1", "relax": "R IH0 L AE1 K S",
         "came": "K EY1 M", "set": "S EH1 T", "do": "D UW1", "leave": "L IY1 V", "one": "W AH1 N",
         "yours": "Y AO1 R Z", "still": "S T IH1 L", "drifting": "D R IH1 F T IH0 NG", "grow": "G R OW1",
         "breath": "B R EH1 TH", "carry": "K AE1 R IY0", "nothing": "N AH1 TH IH0 NG", "holds": "HH OW1 L D Z",
         "as": "AE1 Z", "go": None, "them": None}


def main():
    words, tags, prons = [], {}, {}
    for line in LEX.strip().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        head, pr = line.split(":")
        w, tg = head.split()
        if w in prons:
            raise SystemExit("twice: " + w)
        words.append(w)
        prons[w] = pr.split()
        tags[w] = tg.split(",")
    for w, pr in EXTRA.items():
        if pr and w not in prons:
            words.append(w)
            prons[w] = pr.split()
            tags[w] = ["FN"]
    idx = {w: i for i, w in enumerate(words)}
    for w in words:
        for p in prons[w]:
            b = p.rstrip("012")
            if b not in PH:
                raise SystemExit("%s: %s" % (w, p))
    cats = {s: [] for s in SLOTS}
    for w in words:
        for t in tags[w]:
            if t == "CHAR":
                cats["C"].append(w)
            elif t in cats:
                cats[t].append(w)
    cats["P"] = list(cats["PLACE"])
    cats["CP"] = ["she"]
    cats["PREP"] = PREPS
    for s in SLOTS:
        if not cats[s] and s[0] != "R":
            raise SystemExit("no words for {%s}" % s)
    o = []
    o.append("/* ESPER VOICE: its words and grammar, generated by tools/gen_speak.py (do not edit) */")
    o.append("#define LX_NPH %d" % len(PH))
    o.append("enum { " + ", ".join("XP_" + p for p in PH) + " };")
    o.append("#define LX_NW %du" % len(words))
    ph, ofs = [], []
    for w in words:
        ofs.append(len(ph))
        for p in prons[w]:
            b = p.rstrip("012")
            st = p[len(b):]
            s = 0 if b not in VOW else {"0": 1, "2": 2, "1": 3}.get(st, 3)
            if b == "AH" and st == "0":
                b = "AX"
            ph.append(PH.index(b) | s << 6)
    ofs.append(len(ph))
    o.append("static const uint8_t LX_PH[%d] = {" % len(ph))
    for i in range(0, len(ph), 24):
        o.append("    " + ", ".join(str(x) for x in ph[i:i + 24]) + ",")
    o.append("};")
    o.append("static const uint16_t LX_OFS[LX_NW + 1] = {" + ", ".join(map(str, ofs)) + "};")
    o.append("static const uint8_t LX_FN[LX_NW] = {" + ", ".join("1" if "FN" in tags[w] else "0" for w in words) + "};")
    o.append("static const char *const LX_NAME[LX_NW] = {")    # (the screen shows the word said)
    for i in range(0, len(words), 10):
        o.append("    " + " ".join('"%s",' % w.upper() for w in words[i:i + 10]))
    o.append("};")
    o.append("enum { " + ", ".join("LS_" + s for s in SLOTS) + ", LS_N_ };")
    allc, cofs = [], []
    for s in SLOTS:
        cofs.append(len(allc))
        allc += [idx[w] for w in cats[s]]
    cofs.append(len(allc))
    o.append("static const uint16_t LX_CAT[%d] = {%s};" % (len(allc), ", ".join(map(str, allc))))
    o.append("static const uint16_t LX_CATOFS[LS_N_ + 1] = {%s};" % ", ".join(map(str, cofs)))
    # templates: tokens, uint16: a word (< 0x1000), 0x8000 | slot, 0xF001 , 0xF002 . 0xF003 ! 0xF004 ... ; 0 ends
    toks, tofs, ntpl = [], [], []
    PUN = {",": 0xF001, ".": 0xF002, "!": 0xF003, "...": 0xF004}
    for t in TEXTS:
        ntpl.append(len(tofs))
        for line in TPL[t]:
            tofs.append(len(toks))
            for tk in line.split():
                if tk in PUN:
                    toks.append(PUN[tk])
                elif tk.startswith("{"):
                    toks.append(0x8000 | SLOTS.index(tk[1:-1]))
                else:
                    if tk not in idx:
                        raise SystemExit("not in the lexicon: " + tk)
                    toks.append(idx[tk])
            toks.append(0xFFFF)                        # (the end: not 0, the word "the")
    ntpl.append(len(tofs))
    o.append("#define LX_NTXT %d" % len(TEXTS))
    o.append("static const char *const LX_TXT[LX_NTXT] = {%s};" % ", ".join('"%s"' % t for t in TEXTS))
    o.append("static const uint16_t LX_TOK[%d] = {" % len(toks))
    for i in range(0, len(toks), 16):
        o.append("    " + ", ".join("0x%04X" % x for x in toks[i:i + 16]) + ",")
    o.append("};")
    o.append("static const uint16_t LX_TOFS[%d] = {%s};" % (len(tofs), ", ".join(map(str, tofs))))
    o.append("static const uint8_t LX_TFIRST[LX_NTXT + 1] = {%s};" % ", ".join(map(str, ntpl)))
    for w in ("a", "an", "she", "the"):
        o.append("#define LW_%s %du" % (w.upper(), idx[w]))
    print("\n".join(o))
    sys.stderr.write("%d words, %d phonemes, %d template tokens\n" % (len(words), len(ph), len(toks)))


main()
