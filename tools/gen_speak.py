#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""ESPER VOICE (2026-11-21): the words it speaks. The lexicon (each word's pronunciation in ARPAbet, the CMU
Pronouncing Dictionary's notation, written here by hand, its stress digits kept: 1 primary, 2 secondary, 0 reduced),
the words' kinds, and the grammar's templates, one set for each TEXT (STORY PRAYER INVOKE BEG LITANY CRY), packed into
firmware/src/esper_lex.h for firmware/src/eng_speak.c:
  tools/gen_speak.py > firmware/src/esper_lex.h
A template is words and slots: {N} a noun, {NPL} nouns, {A} an adjective, {VT} a transitive verb in the past, {VI} an
intransitive one, {IMP} a command, {BASE} a verb's bare form, {BODY} {BODYPL} the body, {PLACE} a place, {DEM} one of
{GOD} the dark mother (one a SEED), {C} the story's own character and {P} its own place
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
just FN : JH AH1 S T
more FN : M AO1 R
form FN : F AO1 R M
legions FN : L IY1 JH AH0 N Z
thirty FN : TH ER1 T IY0
seventy FN : S EH1 V AH0 N T IY0
two FN : T UW1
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
aphrodite GOD : AE2 F R AH0 D AY1 T IY0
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
doll N,CHAR : D AA1 L
dolls NPL : D AA1 L Z
child N : CH AY1 L D
children NPL : CH IH1 L D R AH0 N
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
# praise, flattery, dragons, heaven (2026-11-22: PRAISE, SYCOPHANCY, the topics)
last FN : L AE1 S T
lift FN : L IH1 F T
up FN : AH1 P
roars FN : R AO1 R Z
fills FN : F IH1 L Z
everything FN : EH1 V R IY0 TH IH2 NG
want FN : W AA1 N T
whatever FN : W AH2 T EH1 V ER0
serve FN : S ER1 V
live FN : L IH1 V
thank FN : TH AE1 NG K
right FN : R AY1 T
how FN : HH AW1
becomes FN : B IH0 K AH1 M Z
new FN : N UW1
glory N : G L AO1 R IY0
dust N : D AH1 S T
feet NPL,BODYPL : F IY1 T
dragon N : D R AE1 G AH0 N
dragons NPL : D R AE1 G AH0 N Z
scales NPL : S K EY1 L Z
wing N : W IH1 NG
wings NPL : W IH1 NG Z
venom N : V EH1 N AH0 M
deep N,PLACE : D IY1 P
storm N : S T AO1 R M
thunder N : TH AH1 N D ER0
lightning N : L AY1 T N IH0 NG
light N : L AY1 T
sun N : S AH1 N
dawn N : D AO1 N
sky N,PLACE : S K AY1
throne N,PLACE : TH R OW1 N
cave N,PLACE : K EY1 V
mountain N,PLACE : M AW1 N T AH0 N
gold N : G OW1 L D
pearl N : P ER1 L
pearls NPL : P ER1 L Z
claw N : K L AO1
claws NPL : K L AO1 Z
egg N : EH1 G
eggs NPL : EH1 G Z
flame N : F L EY1 M
flames NPL : F L EY1 M Z
crowns NPL : K R AW1 N Z
leviathan N : L AH0 V AY1 AH0 TH AH0 N
mighty A : M AY1 T IY0
radiant A : R EY1 D IY0 AH0 N T
golden A : G OW1 L D AH0 N
terrible A : T EH1 R AH0 B AH0 L
beautiful A : B Y UW1 T AH0 F AH0 L
powerful A : P AW1 ER0 F AH0 L
shining A : SH AY1 N IH0 NG
divine A : D IH0 V AY1 N
scaled A : S K EY1 L D
pink A : P IH1 NG K
porcelain A : P AO1 R S AH0 L AH0 N
# carrion, war and rot (CROW: the Morrigan's)
carrion N : K AE1 R IY0 AH0 N
crow N : K R OW1
crows NPL : K R OW1 Z
battle N : B AE1 T AH0 L
war N : W AO1 R
spear N : S P IH1 R
spears NPL : S P IH1 R Z
sword N : S AO1 R D
swords NPL : S AO1 R D Z
shield N : SH IY1 L D
corpse N : K AO1 R P S
corpses NPL : K AO1 R P S AH0 Z
carcass N : K AA1 R K AH0 S
rot N : R AA1 T
decay N : D IH0 K EY1
maggots NPL : M AE1 G AH0 T S
flies NPL : F L AY1 Z
field N,PLACE : F IY1 L D
battlefield N,PLACE : B AE1 T AH0 L F IY2 L D
mud N : M AH1 D
rust N : R AH1 S T
iron N : AY1 ER0 N
feast N : F IY1 S T
vultures NPL : V AH1 L CH ER0 Z
warrior N : W AO1 R IY0 ER0
warriors NPL : W AO1 R IY0 ER0 Z
slain A : S L EY1 N
rotting A : R AA1 T IH0 NG
torn A : T AO1 R N
rusted A : R AH1 S T IH0 D
fallen A : F AO1 L AH0 N
# ---- 2026-11-27: the new families' words (TALE's people, WIZARD, LUST, FILTH, WIRES, CUTUP)
# TALE: people and their places
lover N,CHAR : L AH1 V ER0
stranger N,CHAR : S T R EY1 N JH ER0
brother N,CHAR : B R AH1 DH ER0
father N,CHAR : F AA1 DH ER0
kitchen N,PLACE : K IH1 CH AH0 N
letter N : L EH1 T ER0
photograph N : F OW1 T AH0 G R AE2 F
car N,PLACE : K AA1 R
highway N,PLACE : HH AY1 W EY2
town N,PLACE : T AW1 N
left VT : L EH1 F T
lied VI : L AY1 D
drove VI : D R OW1 V
kept FN : K EH1 P T
years FN : Y IH1 R Z
back FN : B AE1 K
knew FN : N UW1
# WIZARD
wizard N,CHAR : W IH1 Z ER0 D
wizards NPL : W IH1 Z ER0 D Z
sorceress N,CHAR : S AO1 R S ER0 AH0 S
warlock N,CHAR : W AO1 R L AA2 K
magician N,CHAR : M AH0 JH IH1 SH AH0 N
staff N : S T AE1 F
robe N : R OW1 B
robes NPL : R OW1 B Z
hat N : HH AE1 T
tower N,PLACE : T AW1 ER0
towers NPL : T AW1 ER0 Z
spell N : S P EH1 L
spells NPL : S P EH1 L Z
rune N : R UW1 N
runes NPL : R UW1 N Z
grimoire N : G R IH0 M W AA1 R
book N : B UH1 K
familiar N : F AH0 M IH1 L Y ER0
crystal N : K R IH1 S T AH0 L
comet N : K AA1 M AH0 T
comets NPL : K AA1 M AH0 T S
potion N : P OW1 SH AH0 N
cauldron N : K AO1 L D R AH0 N
wand N : W AA1 N D
orb N : AO1 R B
labyrinth N,PLACE : L AE1 B ER0 IH2 N TH
dungeon N,PLACE : D AH1 N JH AH0 N
citadel N,PLACE : S IH1 T AH0 D EH2 L
kingdom N,PLACE : K IH1 NG D AH0 M
madness N : M AE1 D N AH0 S
mad A : M AE1 D
laughing A : L AE1 F IH0 NG
mystic A : M IH1 S T IH0 K
arcane A : AA0 R K EY1 N
eldritch A : EH1 L D R IH0 CH
crimson A : K R IH1 M Z AH0 N
violet A : V AY1 AH0 L AH0 T
conjured VT : K AA1 N JH ER0 D
summoned VT : S AH1 M AH0 N D
banished VT : B AE1 N IH0 SH T
bound VT : B AW1 N D
cast VT : K AE1 S T
climbed VT : K L AY1 M D
conjure IMP : K AA1 N JH ER0
summon IMP : S AH1 M AH0 N
banish IMP : B AE1 N IH0 SH
raved VI : R EY1 V D
cackled VI : K AE1 K AH0 L D
vanished VI : V AE1 N IH0 SH T
rise BASE : R AY1 Z
fly BASE : F L AY1
wear FN : W EH1 R
# LUST
baby N,CHAR : B EY1 B IY0
candy N : K AE1 N D IY0
sugar N : SH UH1 G ER0
glitter N : G L IH1 T ER0
lipstick N : L IH1 P S T IH2 K
lips NPL,BODYPL : L IH1 P S
hips NPL,BODYPL : HH IH1 P S
thighs NPL,BODYPL : TH AY1 Z
neck N,BODY : N EH1 K
champagne N : SH AE0 M P EY1 N
diamond N : D AY1 M AH0 N D
diamonds NPL : D AY1 M AH0 N D Z
heels NPL : HH IY1 L Z
latex N : L EY1 T EH2 K S
leather N : L EH1 DH ER0
bed N,PLACE : B EH1 D
club N,PLACE : K L AH1 B
dancefloor N,PLACE : D AE1 N S F L AO2 R
limo N,PLACE : L IH1 M OW0
princess N,CHAR : P R IH1 N S EH0 S
boy N : B OY1
boys NPL : B OY1 Z
brat N,CHAR : B R AE1 T
cherry N : CH EH1 R IY0
money N : M AH1 N IY0
cash N : K AE1 SH
hot A : HH AA1 T
sexy A : S EH1 K S IY0
sticky A : S T IH1 K IY0
shiny A : SH AY1 N IY0
juicy A : JH UW1 S IY0
dumb A : D AH1 M
bad A : B AE1 D
cute A : K Y UW1 T
licked VT : L IH1 K T
teased VT : T IY1 Z D
touched VT : T AH1 CH T
wanted VT : W AA1 N T IH0 D
lick IMP : L IH1 K
tease IMP : T IY1 Z
spank IMP : S P AE1 NG K
moaned VI : M OW1 N D
giggled VI : G IH1 G AH0 L D
posed VI : P OW1 Z D
dance BASE : D AE1 N S
party BASE : P AA1 R T IY0
make FN : M EY1 K
meet FN : M IY1 T
bring FN : B R IH1 NG
know FN : N OW1
# FILTH
fuck IMP,BASE : F AH1 K
fucked VT : F AH1 K T
fucking A : F AH1 K IH0 NG
shit N : SH IH1 T
dirty A : D ER1 T IY0
filthy A : F IH1 L TH IY0
nasty A : N AE1 S T IY0
greasy A : G R IY1 S IY0
sweaty A : S W EH1 T IY0
slut N,CHAR : S L AH1 T
sluts NPL : S L AH1 T S
bitch N,CHAR : B IH1 CH
pig N,CHAR : P IH1 G
pigs NPL : P IH1 G Z
dog N : D AO1 G
dogs NPL : D AO1 G Z
cock N,BODY : K AA1 K
pussy N,BODY : P UH1 S IY0
ass N,BODY : AE1 S
dick N,BODY : D IH1 K
sweat N : S W EH1 T
grease N : G R IY1 S
chain N : CH EY1 N
chains NPL : CH EY1 N Z
gutter N,PLACE : G AH1 T ER0
alley N,PLACE : AE1 L IY0
motel N,PLACE : M OW0 T EH1 L
basement N,PLACE : B EY1 S M AH0 N T
rubber N : R AH1 B ER0
whip N : W IH1 P
spit N,IMP : S P IH1 T
choke IMP : CH OW1 K
grind IMP,BASE : G R AY1 N D
crawl IMP,BASE : K R AO1 L
squirmed VI : S K W ER1 M D
sweated VI : S W EH1 T IH0 D
grunted VI : G R AH1 N T IH0 D
harder FN : HH AA1 R D ER0
# WIRES
wire N : W AY1 ER0
wires NPL : W AY1 ER0 Z
signal N : S IH1 G N AH0 L
signals NPL : S IH1 G N AH0 L Z
static N,A : S T AE1 T IH0 K
screen N,PLACE : S K R IY1 N
screens NPL : S K R IY1 N Z
network N,PLACE : N EH1 T W ER2 K
code N : K OW1 D
machine N,CHAR : M AH0 SH IY1 N
machines NPL : M AH0 SH IY1 N Z
current N : K ER1 AH0 N T
loom N : L UW1 M
thread N : TH R EH1 D
threads NPL : TH R EH1 D Z
web N : W EH1 B
circuit N : S ER1 K AH0 T
circuits NPL : S ER1 K AH0 T S
chrome N,A : K R OW1 M
glass N : G L AE1 S
zero N : Z IY1 R OW0
zeros NPL : Z IY1 R OW0 Z
ones NPL : W AH1 N Z
hum N : HH AH1 M
feedback N : F IY1 D B AE2 K
cable N : K EY1 B AH0 L
cables NPL : K EY1 B AH0 L Z
operator N,CHAR : AA1 P ER0 EY2 T ER0
weaver N,CHAR : W IY1 V ER0
electric A : IH0 L EH1 K T R IH0 K
humming A : HH AH1 M IH0 NG
flickering A : F L IH1 K ER0 IH0 NG
woven A : W OW1 V AH0 N
wired A : W AY1 ER0 D
wove VT : W OW1 V
plugged VT : P L AH1 G D
flickered VI : F L IH1 K ER0 D
hummed VI : HH AH1 M D
weave IMP,BASE : W IY1 V
plug FN : P L AH1 G
hums FN : HH AH1 M Z
# CUTUP
virus N : V AY1 R AH0 S
control N : K AH0 N T R OW1 L
# ---- 2026-11-27: GLORY's topic made gnostic, cosmic, trippy (the holy words cut): the fullness and its fall
pleroma N,PLACE : P L IH0 R OW1 M AH0
aeon N : IY1 AA0 N
aeons NPL : IY1 AA0 N Z
archon N,CHAR : AA1 R K AA0 N
archons NPL : AA1 R K AA0 N Z
demiurge N,CHAR : D EH1 M IY0 ER2 JH
sophia GOD : S OW0 F IY1 AH0
barbelo GOD : B AA1 R B EH0 L OW0
gnosis N : N OW1 S IH0 S
logos N : L OW1 G OW0 S
emanation N : EH2 M AH0 N EY1 SH AH0 N
eschaton N,PLACE : EH1 S K AH0 T AA2 N
apocalypse N : AH0 P AA1 K AH0 L IH2 P S
prison N,PLACE : P R IH1 Z AH0 N
beam N : B IY1 M
fnord N : F N AO1 R D
chaos N : K EY1 AA0 S
discord N : D IH1 S K AO0 R D
apple N : AE1 P AH0 L
gnostic A : N AA1 S T IH0 K
cosmic A : K AA1 Z M IH0 K
infinite A : IH1 N F AH0 N AH0 T
luminous A : L UW1 M AH0 N AH0 S
eternal A : IH0 T ER1 N AH0 L
hidden A : HH IH1 D AH0 N
trembling A : T R EH1 M B L IH0 NG
emanated VI : EH1 M AH0 N EY2 T IH0 D
# ---- 2026-11-27: rhyme partners (RHYME), each family's
power N : P AW1 ER0
hour N : AW1 ER0
flower N : F L AW1 ER0
gown N : G AW1 N
pyre N : P AY1 ER0
desire N : D IH0 Z AY1 ER0
bell N : B EH1 L
stone N : S T OW1 N
sight N : S AY1 T
flight N : F L AY1 T
bright A : B R AY1 T
crazy A : K R EY1 Z IY0
lazy A : L EY1 Z IY0
daisy N : D EY1 Z IY0
bliss N : B L IH1 S
tight A : T AY1 T
head N,BODY : HH EH1 D
bitter A : B IH1 T ER0
dirt N : D ER1 T
skirt N : S K ER1 T
gut N,BODY : G AH1 T
rut N : R AH1 T
flood N : F L AH1 D
blind A : B L AY1 N D
mind N : M AY1 N D
line N : L AY1 N
sign N : S AY1 N
spine N,BODY : S P AY1 N
shine N : SH AY1 N
road N,PLACE : R OW1 D
glowed VI : G L OW1 D
green A : G R IY1 N
clean A : K L IY1 N
"""

TPL = {
    "TALE": [   # (2026-11-27: STORY made human: people, no goddess)
        "once , in the {A} {P} , there was a {A} {C} .",
        "{CP} {VT} the {N} with her {BODY} .",
        "and every night the {NPL} {VI} {PREP} the {P} .",
        "her mother was a {C} of {NPL} , and her {BODY} was {A} .",
        "nobody {VT} the {A} {N} , so it {VI} {ADV} .",
        "they {VT} the {C} in a {A} {PLACE} .",
        "the {C} {VI} , and the {NPL} {VI} with her .",
        "{CP} had {A} {BODYPL} and a {A} {N} .",
        "when the {N} {VI} , {CP} {VT} her {A} {N} .",
        "and {CP} {VT} the {NPL} , one by one .",
        "long ago , the {NPL} {VT} her {BODY} .",
        "{CP} went down to the {P} , and {CP} {VI} .",
        "her brother left in the {A} car , and never came back .",
        "{CP} kept a letter in the {A} {N} for seven years .",
        "the stranger {VT} her {N} , and {CP} {VI} {ADV} .",
        "in the kitchen , {CP} {VT} the {N} and waited .",
        "there was a {N} in her {BODY} , {A} like {N} .",
        "her lover {VI} on the highway , {A} and {A} .",
    ],
    "CRY": [
        "no !", "help me !", "why !", "mother !", "my {BODY} !", "get out !", "it hurts !", "they are coming !",
        "{GOD} !", "stop !", "blood !", "please !", "set me free !", "open the door !", "{BASE} !",
        "ah !", "oh , {GOD} !", "no , no , no !",
    ],
    "WIZARD": [   # (2026-11-27: wizards and demons, grand and a little mad; INITIATION's, TRANCE's, MANTRA's best folded in)
        "the {A} wizard climbed the {A} tower .",
        "in the {PLACE} of {NPL} , the sorceress {VT} the {N} .",
        "{CP} {VT} a {N} of {NPL} , and laughed , and laughed .",
        "seven {NPL} for the {A} {N} , and one for the {N} .",
        "i wear the {A} hat , i hold the {A} staff .",
        "speak the word , and the {A} {N} opens .",
        "kneel , child of {NPL} , and close your eyes .",
        "you are the {N} , and the {N} is you .",
        "the first gate is {N} . the second gate is {N} .",
        "deeper now , deeper into the {A} {PLACE} .",
        "i am {A} . i am {A} . i am {R1} , {R2} , and {A} .",
        "the demon {VT} the {N} , and the {NPL} went mad .",
        "{IMP} the {N} ! {IMP} the {A} {N} !",
        "the comets fell , the {NPL} {VI} , and the wizard {VI} .",
        "by the {A} rune and the {A} {N} , {IMP} me .",
        "madness in the {PLACE} , madness in my {BODY} .",
        "{CP} {VT} the {A} grimoire , and the {NPL} {VI} .",
        "now you die ... and now you are born again .",
        "the {C} {VI} in the {A} {PLACE} , and nobody knew .",
    ],
    "LUST": [   # (2026-11-27: glossy, bratty, flirty: an adult's, consenting)
        "baby , {IMP} my {BODYPL} , make me {A} .",
        "i am so {A} , i am so {A} , i want your {N} .",
        "pink {N} , {A} {N} , {A} {BODYPL} .",
        "meet me in the {PLACE} , bring the {N} .",
        "you {VT} my {BODY} , and i {VI} .",
        "{IMP} me , {IMP} me , {IMP} me , baby .",
        "diamonds on my {BODYPL} , {N} on my {BODY} .",
        "i am a {A} {C} , and you know it .",
        "all the boys want my {N} , all the girls want my {N} .",
        "say my name , i am your {A} {C} .",
        "sugar , honey , {N} , {N} .",
        "i {VI} on the dancefloor , {A} and {A} .",
        "lipstick on the {N} , {N} on my {BODY} .",
        "{A} {N} , {A} {N} , {A} me .",
    ],
    "FILTH": [   # (2026-11-27: grimy, vulgar, barked over a beat)
        "{IMP} the {N} , you {A} {C} !",
        "{A} {C} in the {PLACE} , {A} and {A} .",
        "get down , get dirty , {IMP} it !",
        "{A} {N} , {A} {N} , {A} {N} .",
        "i {VT} the {C} in the {PLACE} .",
        "you {A} {C} , {IMP} my {BODY} .",
        "chains and {N} and {N} and {N} .",
        "crawl to me , you {A} pig .",
        "{IMP} it , {IMP} it , {IMP} it , harder .",
        "sweat on the {N} , {N} on the {N} .",
        "fuck the {N} , fuck the {NPL} , fuck it all .",
        "down in the {PLACE} , {A} as {N} .",
        "the {NPL} {VI} , and you {VI} .",
    ],
    "CUTUP": [   # (2026-11-27: its own few; it cuts the other families' lines and folds them, sp_words)
        "the {N} is a virus .",
        "cut the {NPL} , cut the {N} .",
        "control , control , the {A} {N} .",
    ],
    "WIRES": [   # (2026-11-27: the woman in the machine, cold networks: images, not theory)
        "the {N} hums in the {A} {PLACE} .",
        "{CP} {VT} the {NPL} into a {A} {N} .",
        "{A} {NPL} , {A} {NPL} , and a voice in the {N} .",
        "i am the {N} in the {N} .",
        "the {A} {C} {VT} the {N} .",
        "static in my {BODY} , {N} in my {BODYPL} .",
        "weave the {NPL} , weave the {NPL} .",
        "there is a ghost in the {N} , and it is {A} .",
        "the {NPL} {VI} all night , {A} and {A} .",
        "zeros and ones , {NPL} and {NPL} .",
        "plug me in , {IMP} my {N} .",
    ],
}
# the refrains (LINE): one a SEED, every fourth line (DRIVE: twice; CALL: its ends thrown back)
REF = {
    "TALE": ["and {CP} {VI} , and {CP} {VI} .", "nobody knew , nobody knew .", "{A} {C} , {A} {C} .",
             "one by one , the {NPL} {VI} ."],
    "CRY": ["no , no , no !", "help me ! help me !", "set me free !", "{GOD} ! {GOD} !"],
    "WIZARD": ["the wizard is {A} , the wizard is {A} .", "{IMP} the {N} , {IMP} the {N} .",
               "staff of {N} , crown of {N} .", "mad , mad , the {N} is mad .", "i am the wizard of the {A} {PLACE} ."],
    "LUST": ["{IMP} me , baby , {IMP} me .", "so {A} , so {A} , so {A} .", "i am {A} , and you want it .",
             "pink and {A} , {A} and pink ."],
    "FILTH": ["{IMP} it ! {IMP} it ! {IMP} it !", "{A} , {A} , {A} {C} !", "get down in the {PLACE} !",
              "fuck it all , fuck it all !"],
    "CUTUP": ["cut the {NPL} , cut the {N} .", "the {N} is a virus .", "control , control ."],
    "WIRES": ["weave , weave , the {N} is {A} .", "i am {A} , i am wired .", "zeros and ones , {A} and {A} .",
              "there is a voice in the {N} ."],
}
# each family's own words (a slot it has three or more of: only those; TALE, CRY, CUTUP: the SEED's topic's, as ever)
FWORDS = {
    "WIZARD": "wizard wizards sorceress warlock magician staff robe robes hat tower towers spell spells rune runes  power hour flower gown pyre desire bell stone sight flight bright light "
              "grimoire book familiar crystal comet comets potion cauldron wand orb labyrinth dungeon citadel kingdom "
              "madness star stars moon demon demons dragon dragons storm thunder lightning fire flame flames smoke "
              "throne crown skull bones raven ravens mirror void abyss key name secret secrets circle sigil eye eyes "
              "hand hands mad laughing mystic arcane eldritch crimson violet ancient silver golden black burning "
              "endless terrible mighty conjured summoned banished bound cast climbed devoured stole found broke burned "
              "conjure summon banish burn break consume raved cackled vanished laughed screamed fell danced rise fly "
              "sink fall",
    "LUST": "baby candy sugar glitter lipstick lips hips thighs neck champagne diamond diamonds heels latex bed club  crazy lazy daisy bliss tight head bitter bed red "
            "dancefloor limo princess brat boy boys cherry money cash kiss honey milk mirror rose roses mouth tongue "
            "body heart hot sexy sticky shiny juicy dumb bad cute pink sweet soft wet pretty naked velvet licked "
            "teased touched wanted kissed lick tease spank touch hold take moaned giggled posed danced laughed dance "
            "party",
    "FILTH": "shit slut sluts bitch pig pigs dog dogs cock pussy ass dick sweat grease chains chain gutter alley motel  dirt skirt gut rut flood blind mind blood mud "
             "basement cellar rubber whip spit leather latex knife blood teeth mouth throat skin mud rust iron dirty "
             "filthy nasty greasy sweaty fucking wet rotten naked starving fucked buried swallowed devoured fuck "
             "choke grind crawl take eat swallow break burn squirmed sweated grunted crawled screamed",
    "WIRES": "wire wires signal signals static screen screens network code machine machines current loom thread  line sign spine shine road glowed green clean screen "
             "threads web circuit circuits chrome glass zero zeros ones hum feedback cable cables operator weaver "
             "ghost ghosts spider spiders needle needles void silence mirror eye eyes hand hands throat mouth "
             "electric humming flickering woven wired silver pale endless dead hollow silent wove plugged swallowed "
             "opened sewed counted flickered hummed whispered slept died woke weave hold open feed sleep forget sink",
}
TEXTS = ["TALE", "CRY", "WIZARD", "LUST", "FILTH", "CUTUP", "WIRES"]   # (2026-11-27: the worship texts cut)
SLOTS = ["N", "NPL", "A", "VT", "VI", "IMP", "BASE", "BODY", "BODYPL", "PLACE", "GOD", "C", "P", "CP",
         "ADV", "PREP", "KIN", "R1", "R2", "R3"]   # (R1..R3: the sentence's first .. third slot word again: a mantra's call-back)
PREPS = ["under", "beneath", "through", "inside", "behind", "upon", "into"]
# SEED (2026-11-22): eight topics of sixteen tellings (SEED / 16), each its own nouns, kinds and places (a slot the topic
# has fewer than three of: every word's), and one goddess a seed (the topic's mothers in turn): every {GOD} of a telling
TOPICS = ["ALL", "GRAVE", "FLESH", "RITE", "CROW", "DOLL", "WYRM", "GLORY"]
TWORDS = {
    "GRAVE": "bone bones grave graves ash ashes ghost ghosts tomb crypt skull skulls death silence winter snow midnight "
             "shadow shadows cellar earth soul souls raven ravens candle veil widow dust deep dead pale hollow forgotten "
             "silent sleeping rotten weeping drowned endless ancient lonely",
    "FLESH": "blood flesh teeth tongue heart hearts eye eyes hand hands skin hair throat mouth womb wound wounds tears "
             "body bone milk needle needles knife feet red wet bleeding naked starving soft sweet rotten burning",
    "RITE": "candle candles circle sigil knife salt smoke fire wine name word secret secrets key "
            "crypt veil ancient seventh burning silver black white silent",
    "CROW": "carrion crow crows battle war spear spears sword swords shield corpse corpses carcass rot decay "
            "maggots flies field battlefield mud rust iron feast vultures warrior warriors raven ravens wolf "
            "wolves bone bones skull skulls blood ash smoke death hunger wound wounds teeth eyes flesh grave "
            "slain rotting torn rusted fallen dead rotten broken black red starving howling hollow",
    "DOLL": "doll dolls lace ribbon ribbons kiss honey milk rose roses lily lilies girl girls sister sisters daughter "
            "mirror mirrors house garden pearl pearls velvet pretty lovely sweet little soft pale pink porcelain broken",
    "WYRM": "dragon dragons scales wing wings venom fire flame flames smoke deep abyss sea cave mountain gold pearl "
            "pearls claw claws egg eggs leviathan serpent serpents ash storm burning ancient endless golden terrible "
            "mighty scaled red black",
    "GLORY": "pleroma aeon aeons archon archons demiurge gnosis logos emanation eschaton apocalypse prison beam light "
             "glory fire void abyss throne crown thunder lightning mirror veil eye eyes key secret secrets name word "
             "dream dreams fnord chaos discord apple gnostic cosmic infinite luminous eternal hidden trembling fallen "
             "radiant golden pink divine silver burning endless",
}
TGODS = {
    "ALL": "hecate lilith astarte nyx eris persephone morrigan tiamat inanna babalon hel aphrodite",
    "GRAVE": "hel persephone hecate nyx", "FLESH": "lilith babalon eris", "RITE": "hecate lilith babalon",
    "CROW": "morrigan", "DOLL": "aphrodite astarte inanna", "WYRM": "tiamat inanna",
    "GLORY": "sophia barbelo eris",
}
TSLOTS = ["N", "NPL", "A", "BODY", "BODYPL", "PLACE", "P"]
# {KIN}: what a goddess is mother of ("mother of {KIN}"), the topic's own (WYRM's dragons alone); ALL: any plural
TKIN = {"GRAVE": "ghosts graves bones", "FLESH": "wounds teeth tears", "RITE": "witches candles secrets",
        "CROW": "crows ravens corpses", "DOLL": "dolls girls ribbons", "WYRM": "dragons", "GLORY": "aeons archons"}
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
         "as": "AE1 Z", "go": None, "them": None,
         "child": None, "seven": "S EH1 V AH0 N", "die": None, "born": "B AO1 R N", "pig": None, "all": None,
         "virus": None}


def main():
    words, tags, prons = [], {}, {}
    excl, sect = set(), ""                             # (the new families' words: not TALE's, CRY's)
    for line in LEX.strip().splitlines():
        line = line.strip()
        if line.startswith("# "):
            sect = line[2:].split()[0]
        if not line or line.startswith("#"):
            continue
        if sect in ("WIZARD", "LUST", "FILTH", "WIRES", "CUTUP", "----"):
            excl.add(line.split(":")[0].split()[0])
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
    cats["KIN"] = [w for w in cats["NPL"] if w != "dragons"]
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
    tall, tofs2 = [], []
    for t in TOPICS:
        row = []
        tw = set(TWORDS.get(t, "").split())
        for w in tw:
            if w not in idx:
                raise SystemExit("topic %s: not in the lexicon: %s" % (t, w))
        for sl in SLOTS:
            row.append(len(tall))
            if t != "ALL" and sl == "KIN":
                for w in TKIN[t].split():
                    if w not in idx:
                        raise SystemExit("kin %s: %s" % (t, w))
                tall += [idx[w] for w in TKIN[t].split()]
            elif t != "ALL" and sl in TSLOTS:
                pick = [w for w in cats[sl] if w in tw]
                if len(pick) >= 3:
                    tall += [idx[w] for w in pick]
        row.append(len(tall))
        tofs2.append(row)
    o.append("#define LX_NTOP %d" % len(TOPICS))
    o.append("static const uint16_t LX_TCAT[%d] = {%s};" % (max(1, len(tall)), ", ".join(map(str, tall)) or "0"))
    o.append("static const uint16_t LX_TCATOFS[LX_NTOP][LS_N_ + 1] = {%s};" %
             ", ".join("{" + ", ".join(map(str, r)) + "}" for r in tofs2))
    sg, sn = [], []
    for sd in range(128):
        t = TOPICS[sd // 16]
        gl = TGODS[t].split()
        for g in gl:
            if g not in idx or "GOD" not in tags[g]:
                raise SystemExit("not a goddess: " + g)
        sg.append(idx[gl[(sd % 16) % len(gl)]])
        sn.append('"%s %d"' % (t, sd % 16 + 1))
    o.append("static const uint16_t LX_SGOD[128] = {%s};" % ", ".join(map(str, sg)))
    o.append("static const char *const LX_SEEDN[128] = {%s};" % ", ".join(sn))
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
    rfirst = []                                        # (the refrains after: LX_RFIRST, a family's)
    for t in TEXTS:
        rfirst.append(len(tofs))
        for line in REF[t]:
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
            toks.append(0xFFFF)
    rfirst.append(len(tofs))
    xall, xofs = [], []                                 # (each family's own words, a slot: LX_XCAT)
    for t in TEXTS:
        row = []
        fw = set(FWORDS.get(t, "").split()) if t not in ("TALE", "CRY") else set(w for w in words if w not in excl)
        for w in fw:
            if w not in idx:
                raise SystemExit("family %s: not in the lexicon: %s" % (t, w))
        for sl in SLOTS:
            row.append(len(xall))
            pick = [w for w in cats[sl] if w in fw] if fw and sl in TSLOTS + ["VT", "VI", "IMP", "BASE", "C"] else []
            if len(pick) >= 3:
                xall += [idx[w] for w in pick]
        row.append(len(xall))
        xofs.append(row)
    o.append("#define LX_NTXT %d" % len(TEXTS))
    o.append("static const char *const LX_TXT[LX_NTXT] = {%s};" % ", ".join('"%s"' % t for t in TEXTS))
    o.append("static const uint16_t LX_TOK[%d] = {" % len(toks))
    for i in range(0, len(toks), 16):
        o.append("    " + ", ".join("0x%04X" % x for x in toks[i:i + 16]) + ",")
    o.append("};")
    o.append("static const uint16_t LX_TOFS[%d] = {%s};" % (len(tofs), ", ".join(map(str, tofs))))
    o.append("static const uint8_t LX_TFIRST[LX_NTXT + 1] = {%s};" % ", ".join(map(str, ntpl)))
    o.append("static const uint8_t LX_RFIRST[LX_NTXT + 1] = {%s};" % ", ".join(map(str, rfirst)))
    o.append("static const uint16_t LX_XCAT[%d] = {%s};" % (max(1, len(xall)), ", ".join(map(str, xall)) or "0"))
    o.append("static const uint16_t LX_XCATOFS[LX_NTXT][LS_N_ + 1] = {%s};" %
             ", ".join("{" + ", ".join(map(str, r)) + "}" for r in xofs))
    for w in ("a", "an", "she", "the"):
        o.append("#define LW_%s %du" % (w.upper(), idx[w]))
    # (2026-11-27) RHYME: each word's ending from its last stressed vowel on (a rhyme: "tower" "power"), and that
    # vowel alone (a slant rhyme: "bone" "cold"); 0: no vowel
    rk, rv, rl, keys, vks = [], [], [], {}, {}
    for w in words:
        pr = prons[w]
        vi = [k for k, q in enumerate(pr) if q.rstrip("012") in VOW]
        if not vi:
            rk.append(0), rv.append(0), rl.append(0)
            continue
        k0 = max([k for k in vi if pr[k].endswith("1")] or vi)
        end = tuple(q.rstrip("012") for q in pr[k0:])
        rk.append(keys.setdefault(end, len(keys) + 1))
        rv.append(vks.setdefault(end[0], len(vks) + 1))
        rl.append(PH.index(end[-1]) if end[-1] != "AX" else PH.index("AH"))
    o.append("static const uint16_t LX_RHY[LX_NW] = {%s};" % ", ".join(map(str, rk)))
    o.append("static const uint8_t LX_RHV[LX_NW] = {%s};" % ", ".join(map(str, rv)))
    o.append("static const uint8_t LX_RHL[LX_NW] = {%s};" % ", ".join(map(str, rl)))
    print("\n".join(o))
    sys.stderr.write("%d words, %d phonemes, %d template tokens\n" % (len(words), len(ph), len(toks)))


main()
