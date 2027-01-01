#!/bin/sh
# Regression tests: each line is  expected-substring | walon arguments
W=${WALON:-./walon}
pass=0; fail=0
check() { exp="$1"; shift; out=$("$W" "$@" 2>&1); case "$out" in *"$exp"*) pass=$((pass+1));; *) fail=$((fail+1)); echo "FAIL: walon $* -> $out (expected: $exp)";; esac; }
check "måjhon"        house
check "tchanter"      "to sing"
check "magnî"         eats
check "måjhon"        -f fr -t wa maison
check "house"         -f wa -t en måjhon
check "house"         -f wa -t en majhon
check "maison"        -f wa -t fr måjhon
check "måjhon"        -f feller -d liege mohon
check "pexhon"        -f feller -d liege pèhon
check "pexhon"        -f feller -d namur pèchon
check "tchapea"       -f feller -d namur tchapia
check "fish"          -f feller -t en pèchon
check "black"         -f feller -t en nwêr
check "tchapia"       -f wa -t feller -d namur tchapea
check "pèhon"         -t feller -d liege fish
check "horse"         -f feller -d namur -t en tchivau
check "dog"           -f wa -t en -g "li tchén"
check '"rifondou":"måjhon"' --json house
check "rows:"         --stats
# grammar: English -> Walloon
check "Li tchén magne do pwin."            -g "the dog eats bread"
check "Dji vos inme."                      -g "I love you"
check "Mi måjhon est grande."              -g "my house is big"
check "Nos alans a Lidje dimwin."          -g "we are going to Liège tomorrow"
check "Dj' a fwin."                        -g "I am hungry"
check "Ele n' a nén magnî li peme."        -g "she did not eat the apple"
check "Dj' a veyou li tchén."              -g "I have seen the dog"
check "Dji va tchanter."                   -g "I am going to sing"
check "Wice est l' eglijhe ?"              -g "where is the church?"
check "Cwè ç' ki vos voloz ?"                 -g "what do you want?"
check "Dji n' pou nén vini ouy."           -g "I can not come today"
# grammar: Walloon -> English
check "The dog eats some bread."           -f wa -t en -g "li tchén magne do pwin"
check "I love you."                        -f wa -t en -g "dji t' voe voltî"
check "She did not eat the apple."         -f wa -t en -g "ele n' a nén magnî li peme"
check "I am hungry."                       -f wa -t en -g "dj' a fwin"
check "The children play in the garden."   -f wa -t en -g "les efants djouwèt dins li djårdén"
check "He could not come."                 -f wa -t en -g "i n' a nén peu vini"
check "What do you want?"                  -f wa -t en -g "Cwè ç' ki vos voloz ?"
check "Do you want to drink a beer?"       -f wa -t en -g "Est ç' ki vos voloz boere ene bire ?"
# conjugation and analysis
check "tchantrè"                           -c tchanter
check "finixhans"                          -c fini
check "tchanter (to sing), future, nos"    --analyze tchantrans
check "vey (to see), present, dji"         --analyze voe
# tenses
check "Dji tchantéve."                     -g "I used to sing"
check "Dj' årè tchanté."                   -g "I will have sung"
check "Dj' åreu tchanté."                  -g "I would have sung"
check "Dj' aveu tchanté."                  -g "I had sung"
check "Tchantez !"                         -g "sing!"
check "Tchantans !"                        -g "let's sing!"
check "Ni tchantez nén !"                  -g "don't sing!"
check "I was singing."                     -f wa -t en -g "dji tchantéve"
check "I had sung."                        -f wa -t en -g "dj' aveu tchanté"
check "I will have sung."                  -f wa -t en -g "dj' årè tchanté"
check "I would have sung."                 -f wa -t en -g "dj' åreu tchanté"
check "I had not eaten."                   -f wa -t en -g "dji n' aveu nén magnî"
check "Let's sing!"                        -f wa -t en -g "tchantans !"
check "Don't sing!"                        -f wa -t en -g "ni tchantez nén !"
check "Mi vatche a morou."                 -g "my cow died"
check "My cow died."                       -f wa -t en -g "mi vatche a morou"
check "il a morou"                         died
check "Mi vatche moûrt."                   -g "my cow is dying"
# parallel text (1.1)
check "Zande a moussî."                    -f fr -t wa -g "Alex entra."
check "Le ciel est tout blanc."            -f wa -t fr -g "Li cir est tot blanc."
check "examples:"                          -x castle
check "Li tchestea est fayé"               -x castle
check "130 sentences"                      -f wa --corpus tchestea
n=2704; [ -f ptitprince.tsv ] && n=4188
check "parallel sentences (French/Walloon/English): $n" --stats
check "\"examples\":["                     --json -x 1 cow
check "walon 2.3"                          --version
# learned from the parallel text (1.4)
check "Zande a moussî."                    -g --corpus-file /dev/null "Alex went in."
check "Comprindoz ?"                       -g --corpus-file /dev/null "Do you understand?"
check "L' avoz veyou ?"                    -g --corpus-file /dev/null "Did you see it?"
check "E-st i possibe ?"                   -g --corpus-file /dev/null "Is it possible?"
check "I n' a nén co rinoncî."             -g --corpus-file /dev/null "He has not given up yet."
check "I s' a levé."                       -g --corpus-file /dev/null "He got up."
check "Onk des tchivås aveut morou."       -g --corpus-file /dev/null "One of the horses had died."
check "I gn aveut on feu."                 -g --corpus-file /dev/null "There was a fire."
check "Li tchapea da Zande est rodje."     -g --corpus-file /dev/null "Alex's hat is red."
check "C' est net, a-t i dit."            -g --corpus-file /dev/null "It's clean, he said."
check "Ké bouneur !"                       -g --corpus-file /dev/null "What happiness!"
check "Mi fi a shijh ans."                 -g --corpus-file /dev/null "My son is six"
check "Vnoz vaici !"                       -g --corpus-file /dev/null "Come here!"
check "Loukîz çoula !"                     -g --corpus-file /dev/null "Look at that."
check "vårlet"                             valet
check "Li cir est tot blanc."              -g --corpus-file /dev/null "The sky is completely white."
# reference forms from croejhete.walon.org (1.3)
check "Djel voe."                          -g --corpus-file /dev/null "I see him"
check "Dji nel voe nén."                   -g --corpus-file /dev/null "I don't see him"
check "Dji l' a veyou."                    -g --corpus-file /dev/null "I have seen him"
check "I mel dene."                        -g --corpus-file /dev/null "he gives it to me"
check "Dji lî dene li pwin."               -g --corpus-file /dev/null "I give him the bread"
check "I lzî cåze."                        -g --corpus-file /dev/null "he talks to them"
check "Elle est avou zels."                -g --corpus-file /dev/null "she is with them"
check "C' est da mi."                      -g --corpus-file /dev/null "it is mine"
check "I met."                             -g --corpus-file /dev/null "he puts"
check "Nos tchantins."                     -g --corpus-file /dev/null "we were singing"
check "I magnrint."                        -g --corpus-file /dev/null "they would eat"
check "Dji n' a nén d' pwin."              -g --corpus-file /dev/null "I have no bread"
check "Dji n' tchante måy."                -g --corpus-file /dev/null "I never sing"
check "Nolu n' tchante."                   -g --corpus-file /dev/null "nobody sings"
check "I fåt ki dji tchante."              -g --corpus-file /dev/null "I must sing"
check "Dji vou ki vos tchantoxhe."         -g --corpus-file /dev/null "I want you to sing"
check "Wice ç' k' i vikèt ?"               -g --corpus-file /dev/null "where do they live?"
check "les efants do viyaedje"             -g --corpus-file /dev/null "the children of the village"
check "Dinez mel !"                        -g --corpus-file /dev/null "give it to me!"
check "tchantanxhe"                        -c tchanter
check "seuye"                              -c esse
check "He gives it to me."                 -f wa -t en -g --corpus-file /dev/null "I mel dene."
check "I never sing."                      -f wa -t en -g --corpus-file /dev/null "Dji n' tchante måy."
check "I must sing."                       -f wa -t en -g --corpus-file /dev/null "I fåt ki dji tchante."
check "I want you to sing."                -f wa -t en -g --corpus-file /dev/null "Dji vou ki vos tchantoxhe."
# English side of the parallel text (1.2)
check "Zande a moussî."                    -f en -t wa -g --corpus-file /dev/null "Alex went in."
check "Alex went in."                      -f wa -t en -g "Zande a moussî."
check "Le château est malade"              -f en -t fr -g "The castle is sick; it is in a cold sweat."
check "en: The castle is sick"             -x castle
check "19 sentences"                       -f en --corpus pond
check "Dj' aveu tchanté."                  -g --corpus-file /dev/null "I had sung"
# words from Ch. Denis, stored as rifondou, spelled for Namur by rule
check "abîye"         -t feller -d namur abbey
check "aubricot"      -t feller -d namur apricot
check "aubîye"        -u -t feller -d namur bee
check "aubricot"      -f fr -t feller -d namur abricot
check "poli"          henhouse
check "henhouse"      -f wa -t en poli
check "abbey"         -f feller -d namur -t en abîye
check "abeye"         abbey
# passive, and two verbs joined by "and"
check "Mi måjhon est fwaite di rodjès brikes."  -g "My house is made of red bricks"
check "Li pwin est magnî."                      -g "The bread is eaten"
check "Li pwin n' est nén magnî."               -g "The bread is not eaten"
check "Li pwin a stî magnî."                    -g "The bread has been eaten"
check "ayir et dj' a atchté do pwin."           -g "I went to the market yesterday and bought some bread."
# Namur sentences (tables and rules in Ch. Denis, pp. 526-544)
check "Mi maujon èst faîte di rodjès brikes."   -g -t feller -d namur "My house is made of red bricks"
check "I tchantenut."                           -g -t feller -d namur "They sing."
check "Nos tchantin.n'."                        -g -t feller -d namur "We were singing."
check "Djè l' sé."                              -g -t feller -d namur "I know it."
check "Nos-avans on tchin."                     -g -t feller -d namur "We have a dog."
check "Dji vwè l'abîye."                        -g -t feller -d namur "I see the abbey."
check "I-gn-a "                                 -g -t feller -d namur "There is a dog on the table."
check "tchantereûve"                            -c -t feller -d namur tchanter
check "finichenut"                              -c -t feller -d namur fini
check "I gn a on tchén so l"                    -g "There is a dog on the table."
# passive and noun after an article, Walloon -> English
check "The bread is eaten."                     -f wa -t en -g "Li pwin est magnî."
check "is made of"                              -f wa -t en -g "Mi måjhon est fwaite di rodjès brikes."
check "divni"         "to become"
# meanings corrected against the French headword
check "dawn"          -f wa -t en aireu
check "corn (on the foot)" -f wa -t en agaesse
# relative clauses
check "L' ome ki vike chal est mi fré."                 -g "The man who lives here is my brother."
check "Li måjhon ki nos avans atchté est grande."       -g "The house that we bought is big."
check "L' ome ki dj' a veyou est mi soçon."             -g "The man I saw is my friend."
check "Dji voe l' ome ki vike chal."                    -g "I see the man who lives here."
check "C' est mi ki tchante."                           -g "It is me who sings."
check "Li ci ki doime n' magne nén."                    -g "He who sleeps does not eat."
check "Li måjhon ewou ç' ki dji vike est grande."       -g "The house where I live is big."
check "L' ome ki li tchén est noer est mi soçon."       -g "The man whose dog is black is my friend."
check "Li gamén ki dji lî a diné li pwin est mi fré."   -g "The boy that I gave the bread to is my brother."
check "Kinoxhoz l' ome ki tchante ?"                       -g "Do you know the man who sings?"
check "I m' a conté k' il esteut hode."                 -g "He told me that he was tired."
check "Dji sai kî ç' ki tchante."                       -g "I know who sings."
check "Ci tchén la est noer."                           -g "That dog is black."
check "L'ome qui vike chal èst mi frére."               -g -t feller -d namur "The man who lives here is my brother."
# everyday words and word order (1.7)
check "Les tchéns corèt." -g --corpus-file /dev/null "The dogs run."
check "Li tchén et li tchet doirmèt." -g --corpus-file /dev/null "The dog and the cat sleep."
check "Li måjhon do rwè est grande." -g --corpus-file /dev/null "The house of the king is big."
check "Å matén, dji magne do pwin." -g --corpus-file /dev/null "In the morning I eat bread."
check "Après li guere, les omes ont rivnou." -g --corpus-file /dev/null "After the war, the men came back."
check "Djel voe sovint." -g --corpus-file /dev/null "I often see him."
check "Dj' a seulmint on tchivå." -g --corpus-file /dev/null "I only have a horse."
check "Dj' a bråmint des pemes." -g --corpus-file /dev/null "I have many apples."
check "Nos avans deus vatches." -g --corpus-file /dev/null "We have two cows."
check "Dji kinoxhe l' ome." -g --corpus-file /dev/null "I know the man."
check "Dji sai li response." -g --corpus-file /dev/null "I know the answer."
check "I s' end va." -g --corpus-file /dev/null "He leaves."
check "I kite li måjhon." -g --corpus-file /dev/null "He leaves the house."
check "Li feme låve li tchimijhe." -g --corpus-file /dev/null "The woman washes the shirt."
check "Les omes boevèt del bire et les femes boevèt del aiwe." -g --corpus-file /dev/null "The men drink beer and the women drink water."
check "I fåt ki les efants doimèxhe." -g --corpus-file /dev/null "The children must sleep."
check "Li finiesse est sketêye." -g --corpus-file /dev/null "The window is broken."
check "Mi sour ovre dins li coujhene pask' elle a frèd." -g --corpus-file /dev/null "My sister works in the kitchen because she is cold."
check "Il a rovyî si tchapea." -g --corpus-file /dev/null "He forgot his hat."
check "Marie et Paul tchantèt." -g --corpus-file /dev/null "Marie and Paul sing."
check "The woman washes the shirt." -g -f wa -t en --corpus-file /dev/null "Li feme låve li tchimijhe."
# with the Esplicant motî (1.8)
check "xhamea" -f feller -t wa chamia
check "hoûssî" -f feller -t wa xheuzi
check "adoption" -f wa -t en anodaedje
check "L' ouxh est vert." -g --corpus-file /dev/null "The door is green."
check "Dji voe èn ome." -g --corpus-file /dev/null "I see a man."
check "Dji vwè on' ome." -g -t feller -d namur --corpus-file /dev/null "I see a man."
# inflected words, and near spellings as suggestions only (2.0)
check "burst, popped, punctured, dead, exhausted, worn out" -f wa -t en creveye
check "feminine of crevé" -f wa -t en crevêye
check "eaten   (past participle of magnî)" -f wa -t en magnêye
check "to sing   (present of tchanter)" -f wa -t en tchantans
check "(plural of tchén)" -f wa -t en tchéns
check "did you mean: eleve" -f wa -t en djeléve
check "dimorer" -f wa -t en dmorer
check "arrival" -f wa -t en arivêye
check "oar" -f wa -t en naiviron
check "task" -f wa -t en bouye
# Walloon -> English (2.1)
check "We have two cows." -g -f wa -t en --corpus-file /dev/null "Nos avans deus vatches."
check "My daughter received a letter." -g -f wa -t en --corpus-file /dev/null "Mi feye a riçû ene lete."
check "The old man who sings is my grandfather." -g -f wa -t en --corpus-file /dev/null "Li vî ome ki tchante est m' grand-pere."
check "How many children do you have?" -g -f wa -t en --corpus-file /dev/null "Kibén d' efants avoz v' ?"
check "If I had money, I would buy a house." -g -f wa -t en --corpus-file /dev/null "Si dj' aveu des cwårs, dj' atchtreu ene måjhon."
check "The horse is bigger than the cow." -g -f wa -t en --corpus-file /dev/null "Li tchvå est pus grand kel vatche."
check "Hello, how are you?" -g -f wa -t en --corpus-file /dev/null "Bondjoû, comint va-t i ?"
check "Alex took Monsieur's hand again." -g -f wa -t en --corpus-file /dev/null "Zande a rpris l' mwin da Monsieu."
check "He is eight years old." -g -f wa -t en --corpus-file /dev/null "Il a hût ans."
check "There was a noise in the room." -g -f wa -t en --corpus-file /dev/null "I gn aveut on brut dins l' plaece."
check "Alex turned round." -g -f wa -t en --corpus-file /dev/null "Zande s' a rtourné."
check "Yes, said Alex." -g -f wa -t en --corpus-file /dev/null "— Oyi, a-t i dit Zande."
check "You have to be quiet." -g -f wa -t en --corpus-file /dev/null "I vs fåt esse påjhûle."
check "I must go to the town." -g -f wa -t en --corpus-file /dev/null "I fåt ki dji voye al veye."
check "She did not come yesterday." -g -f feller -d namur -t en --corpus-file /dev/null "Èle n'a nin v'nu ayîr."
check "The children play in the field." -g -f feller -d namur -t en --corpus-file /dev/null "Lès-èfants djouwenut dins li tchamp."
check "Li vî ome a pierdou si tchapea." -g --corpus-file /dev/null "The old man lost his hat."
# accents tell words apart (2.2)
check "cou  →  arse, ass, buttocks" -f wa -t en cou
check "rear end" -f wa -t en cou
check "bottom" -f wa -t en cou
check "with other accents: coû = yard; çou = this" -f wa -t en cou
check "yard, court, courtyard" -f wa -t en coû
check "hindquarters" -f wa -t en cu
check "sin" -f fr -t en péché
if ./walon -f wa -t en cou | head -1 | grep -qE "yard|court|this"; then fail=$((fail+1)); echo "FAIL: cou mixed with coû/çou"; else pass=$((pass+1)); fi
# learned from Li Ptit Prince (2.3)
check "Hello, said the fox." -g -f wa -t en --corpus-file /dev/null "— Bondjoû, derit i li rnåd."
check "He answered" -g -f wa -t en --corpus-file /dev/null "I responda:"
check "sat down on a stone." -g -f wa -t en --corpus-file /dev/null "Li ptit prince s' ashida so ene pire."
check "Draw me a sheep!" -g -f wa -t en --corpus-file /dev/null "Dessinez-me on bedot!"
check "You have to look at them." -g -f wa -t en --corpus-file /dev/null "I les fåt rwaitî."
check "I wondered what it was." -g -f wa -t en --corpus-file /dev/null "Dji m' dimanda cwè çki c' esteut."
check "I have a hundred thousand francs." -g -f wa -t en --corpus-file /dev/null "Dj' a cint meye francs."
check "Bondjoû." -g --corpus-file /dev/null "Good morning."
check "Oyi, a-t i dit li rwè." -g --corpus-file /dev/null "\"Yes,\" said the king."
check "Trinte munutes." -g --corpus-file /dev/null "Thirty minutes."
check "Cwè ç' ki ça vout dire ?" -g --corpus-file /dev/null "What does that mean?"
check "Dj' a céncwante troes bedots." -g --corpus-file /dev/null "I have fifty-three sheep."
check "c' est on sierpint." -g --corpus-file /dev/null "It's not a hat, it's a snake."
check "Nos alans a Lidje dimwin. Dj' a fwin." -g --corpus-file /dev/null "We are going to Liège tomorrow. I am hungry."
check "planet, horoscope" -f wa -t en planete
# importer for moti.walon.org, on a short saved extract
if command -v python3 >/dev/null 2>&1; then
  tmp=$(mktemp -d); mkdir "$tmp/source-check"; cp lexicon.tsv "$tmp/"
  python3 tools/import_moti.py --from tools/testdata --out "$tmp" >/dev/null
  if grep -q "^chair	xhame	chaise	m" "$tmp/moti.tsv" && grep -q "^chamia	xhamea	variant" "$tmp/variants.tsv" && grep -q "^xheuzi	hoûssî	ref" "$tmp/variants.tsv"
  then pass=$((pass+1)); else fail=$((fail+1)); echo "FAIL: tools/import_moti.py"; fi
  rm -rf "$tmp"
fi
echo "passed $pass, failed $fail"
[ $fail -eq 0 ]
