# Lessons: image cards NPCs can teach

A lesson is a short deck of 240x160 picture cards the player flips through
in-game. Each card is one idea, tagged with a rung of the SOA verb ladder, and
every lesson ends with one check question.

    content/*.yaml  --build_lessons.py-->  graphics/lessons/<id>/*.bin
                                           src/data/lessons_gen.h
                                           include/constants/lessons.h

The generated files are committed, so a plain `make` needs no Python
packages. You only need Pillow and PyYAML when you change a lesson.

## Workflow

    pip install pillow pyyaml
    python3 tools/quiz/lessons/build_lessons.py    # render every lesson
    # look at graphics/lessons/<id>/preview/*.png
    make                                            # normal ROM
    make tidy && make LESSON_DEBUG=1                # ROM that boots into the lesson browser

Run `make tidy` when switching between a normal and a LESSON_DEBUG build.
In the debug browser, leaving a lesson (B, or finishing it) opens the next one.

The builder fails loudly if text does not fit a card (`CardError`), so a
lesson that builds is a lesson that renders.

## Buttons in the viewer

Most cards are split into items (a list row, a timeline point, a bullet, a
table). One item is in the spotlight and the rest of the card is dimmed.

| Button | Card | Check question |
|---|---|---|
| D-pad | move the spotlight that way. With nothing further that way, Right/Down turn to the next card and Left/Up to the previous one | Up/Down move through the answers. Left goes back a card |
| A | open the spotlit item's detail, else the card's detail, else next card | confirm the highlighted answer |
| R / L | jump to next / previous level | L = review the cards |
| SELECT | one-screen recap | |
| B | back, or exit the lesson | exit |

Items that open their own detail show a small A badge.

The check question never submits from the D-pad. No answer is highlighted
when the card opens, so pressing A does nothing until the player has moved
onto an answer. The highlighted answer is always shown in full and grows to
fit its text, while the other answers shrink to one line with an ellipsis.

## Writing a lesson

One YAML file per lesson in `content/`. Top-level keys:

    id: S1_L01                      # folder + C symbol
    const: LESSON_DATES_AND_LAGS    # constant used in scripts
    name: Dates & Lags
    cards: [...]                    # in ladder order
    recap: {heading, bullets: [{level, text}]}

Levels (tabs): `list`, `describe`, `compare`, `calc`, `trap`, `quiz`.
Keep cards grouped by level in that order, because L/R jump by level.

Card types (see `cards.py` for the fields each one takes):

| type | Use it for |
|---|---|
| `title` | lesson name plus what the player will be able to do |
| `list` | up to 5 numbered items with a short note each |
| `timeline` | points on a line, optional spans between them |
| `term` | one definition, bullets, an example |
| `compare` | two columns plus a "Key:" line |
| `calc` | small table, steps, boxed result |
| `memo` | a flawed memo with FLAW and FIX (critique practice) |
| `check` | the question: `options` is a list of 2 to 4 answers, `answer` is the number of the correct one, plus `right` and `wrong` result cards |

Any normal card can carry a `detail:` card, shown with A. Wrap a phrase in
`*asterisks*` to colour it. `s1_l01_dates_and_lags.yaml` uses every type.

The templates decide what the spotlight stops on, so you get in-card
navigation for free. To give one item its own detail, add `detail:` to that
entry. This works on list items, timeline points and spans, term bullets,
compare points and calc steps. Bullets, points and steps are normally plain
strings; write them as `{text: ..., detail: {...}}` to attach one:

    items:
      - name: Incurral date
        note: insured event happens
        detail:
          type: term
          heading: Incurral (loss) date
          body: The date the event that *creates the liability* occurs.

The builder works out which item each D-pad direction leads to from where
the items sit on the card (`link_items` in `build_lessons.py`).

## Hooking a lesson to an NPC or sign

    showlesson LESSON_DATES_AND_LAGS
    goto_if_eq VAR_RESULT, FALSE, SomeMap_EventScript_NotPassed

`showlesson` fades out, runs the viewer, and returns to the script.
`VAR_RESULT` is TRUE when the player answered the check question correctly.
See `data/maps/ViridianCity_School/scripts.inc` for a sign that gives a
one-time reward on a pass.

Every lesson spot opens with a two-line menu so the original dialogue is
never lost:

    SomeMap_EventScript_Sign::
        lockall
        lessonmenu SomeMap_EventScript_Sign_Talk, MULTICHOICE_LESSON_READ
        ... lesson intro, showlesson, prize ...

    SomeMap_EventScript_Sign_Talk::
        msgbox SomeMap_Text_Sign, MSGBOX_SIGN   @ the untouched vanilla script
        end

`lessonmenu` (asm/macros/event.inc) shows LESSON / READ for signs and
objects, or LESSON / TALK for people (`MULTICHOICE_LESSON_TALK`, the
default). LESSON falls through, TALK or READ jumps to the `_Talk` label,
and B ends the script. Put the whole vanilla script under `_Talk`,
including anything it does besides talk (Fame Checker entries, items,
flags), and keep the lesson branch free of those side effects.

## Where the Section 1 lessons are

| Lesson | Spot | First-pass prize |
|---|---|---|
| S1.L01 Dates & Lags | Viridian School blackboard | Potion |
| S1.L02 Unpaid Claim Pieces | Viridian School notebook | Poke Ball |
| S1.L03 Basis, Margin & Controls | Viridian Pokemon Center gentleman | Antidote |
| S1.L04 What Moves the Lags | Viridian Forest, sign on the path east of the entrance (39,59) | Potion |
| S1.L05 Reserve Cells & LAE | Viridian Forest, sign in the middle (28,44) | Poke Ball |
| S1.L06 Reserve Methods | Viridian Forest, sign on the west path before the exit (9,29) | Paralyze Heal |
| S1.L07 Development Method | Pewter City Trainer Tips sign | Super Potion |
| S1.L08 Stochastic Reserving | Pewter Pokemon Center gentleman | Awakening |
| S1.L09 Picking a Method | Pewter Gym sign | Great Ball |

## Where the Flow of Funds lessons are (Pewter Museum)

| Lesson | Spot | First-pass prize |
|---|---|---|
| S1.F01 Supply, Demand & Price | 1F, Aerodactyl fossil case | Potion |
| S1.F02 Who Pays for Care | 1F, Kabutops fossil case | Poke Ball |
| S1.F07 Income & Spending | 1F, old man | Repel |
| S1.F03 Agency & Licensure | 2F, scientist | Antidote |
| S1.F04 Physician Supply & Groups | 2F, man near the moon stone | Awakening |
| S1.F05 Hospital Money Flow | 2F, moon stone case | Escape Rope |
| S1.F06 Hospital Competition | 2F, space shuttle | Super Potion |
| S1.F08 Canada: The System | 2F, old man | Great Ball |
| S1.F09 Canada: Transfers | 2F, little girl | Paralyze Heal |
| S1.F10 Canada: Sustainability | 2F, her father | Super Potion |

The 1F back room (Old Amber, move tutor) is unchanged.

## Where the Section 2 lessons are (Route 4 to Cerulean)

| Lesson | Spot | First-pass prize |
|---|---|---|
| S2.L01 Claim Triangles | Route 4 Pokemon Center, gentleman | Potion |
| S2.L02 Age-to-Ultimate | Route 4 Pokemon Center, newspaper | Poke Ball |
| S2.L03 Completion Factors | Mt. Moon 1F, Zubat warning sign (19,26) | Escape Rope |
| S2.L04 Averaging Factors | Mt. Moon 1F, fossil digger (after his Brock line) | Repel |
| S2.L05 Ultimate, IBNR & Tail | Route 4 route sign east of Mt. Moon (34,7) | Antidote |
| S2.L06 Recent Months | Cerulean Pokemon Center, gentleman | Super Potion |
| S2.L07 What Bends the Pattern | Cerulean City Trainer Tips sign (19,32) | Paralyze Heal |
| S2.L08 Margin & Run-Out | Cerulean Gym sign | Great Ball |

Each prize has its own flag (`FLAG_LESSON_REWARD_*` in `include/constants/flags.h`).

## Where the Section 3 lessons are (Route 5 to Vermilion)

None are on the S.S. Anne, because the ship leaves for good after the
captain scene and its lessons would be lost.

| Lesson | Spot | First-pass prize |
|---|---|---|
| S3.L01 Non-IBNR Reserves Map | Route 5 Underground Path sign (32,32) | Potion |
| S3.L02 UPR and Contract Reserves | Route 6 Underground Path sign (21,15) | Poke Ball |
| S3.L03 Provider Liabilities | Vermilion Pokemon Center, hiker | Super Potion |
| S3.L04 PDR: What and When | Vermilion Harbor sign (34,18) | Repel |
| S3.L05 PDR: Calculating | Vermilion house 3, letter on the table | Great Ball |
| S3.L06 PDR: Assumptions | Vermilion Gym sign (keeps its Fame Checker entry) | Paralyze Heal |
| S3.L07 ASOP 5 Incurred Claims | Vermilion Mart, balding man (he wanders) | Antidote |
| S3.L08 ASOP 42 Other Liabilities | Pokemon Fan Club, left rules sign | Awakening |
| S3.L09 ASOP 7 Cash Flow Analysis | Pokemon Fan Club, right rules sign | Burn Heal |
| S3.L10 ASOP 23 and 41 | Vermilion City sign (33,6) | Escape Rope |

## Where the Section 4a lessons are (Route 9 to Route 8)

All are on the way from Cerulean through Rock Tunnel to Lavender and on to
Celadon, so none can be missed.

| Lesson | Spot | First-pass prize |
|---|---|---|
| S4.L01 Premium Accounting | Route 9 sign (29,7) | Potion |
| S4.L02 Claims Expense | Route 10 Pokemon Center, youngster | Poke Ball |
| S4.L03 Expenses and ASO | Route 10 north Rock Tunnel sign (7,21) | Antidote |
| S4.L04 Sharing the Risk | Rock Tunnel 1F sign (14,33) | Repel |
| S4.L05 Refunds, Corridors | Route 10 south Rock Tunnel sign (15,59) | Escape Rope |
| S4.L06 Two Views of Claims | Lavender Pokemon Center, gentleman | Super Potion |
| S4.L07 Who Reports What | Lavender Town sign (15,11) | Great Ball |
| S4.L08 GAAP for Insurers | Lavender Mart, balding man | Awakening |
| S4.L09 Statutory vs GAAP | Volunteer House, fan magazine (keeps its Fame Checker entry) | Paralyze Heal |
| S4.L10 Actuarial Opinion | Pokemon Tower sign (21,7) | Ice Heal |
| S4.L11 ASOP 21 | Route 8 Underground Path sign (16,5) | Full Heal |

## Where the Section 4b lessons are (Celadon)

Route 7, Celadon (except its gym and the Rocket Hideout) and the Pokemon Tower
form the RBC area: their trainers and Growlithe, Vulpix, Gastly, Cubone and
Haunter ask Section 4b questions.

| Lesson | Spot | First-pass prize |
|---|---|---|
| S4.L12 Why RBC? | Dept Store 1F floor guide (9,11) | Potion |
| S4.L13 The RBC Formula | Dept Store 2F floor sign (4,1) | Poke Ball |
| S4.L14 H2 Underwriting | Dept Store 4F, man buying a Poke Doll | Antidote |
| S4.L15 The Other H's | Dept Store 5F floor sign (8,1) | Super Potion |
| S4.L16 RBC Shortcuts | Dept Store roof, cooltrainer | Great Ball |
| S4.L17 Reinsurance Types | Celadon Trainer Tips sign (33,16) | Repel |
| S4.L18 Risk Transfer | Condominiums 3F, middle computer (4,9)-(5,9) | Escape Rope |
| S4.L19 Structured Re | Game Corner, balding man at the slots | Full Heal |
| S4.L20 ROE and DuPont | Celadon Pokemon Center, youngster | Paralyze Heal |
| S4.L21 Performance Ratios | Restaurant, man at the counter | Ice Heal |

## Where the Section 5 lessons are (Fuchsia, Medicare)

Routes 12 to 15 and Fuchsia teach Medicare. Venonat, Gloom and Ditto ask
Section 5 questions in the wild; Koga's four Pokemon each get a scenario.
The Part D lesson uses the study note's 2025 deductible estimate (555).

| Lesson | Spot | First-pass prize |
|---|---|---|
| S5.L01 Medicare Basics | Route 12 sign (17,13) | Potion |
| S5.L02 Parts A and B | Route 13 Trainer Tips (21,14) | Poke Ball |
| S5.L03 Medigap, Funding | Route 13 Trainer Tips (37,6) | Antidote |
| S5.L04 Paying Providers | Route 14 sign (17,12) | Super Potion |
| S5.L05 MA Bids, Rebates | Route 15 sign (41,11) | Great Ball |
| S5.L06 Risk, Stars, MLR | Fuchsia City sign (31,18) | Repel |
| S5.L07 Part D Design | Fuchsia Pokemon Center, man | Paralyze Heal |
| S5.L08 Part D Subsidies | Fuchsia Pokemon Center, cooltrainer | Awakening |
| S5.L09 Extra MA Benefits | Fuchsia Mart, gentleman | Ice Heal |
| S5.L10 MA Bid Data | Safari Zone office, worker | Full Heal |
| S5.L11 ESRD in MA | Warden's House, fossil display (4,4)-(5,4) | Ultra Ball |

## Where the Section 6 lessons are (Saffron, Regulation)

Saffron has no grass, so Section 6 has no wild questions: Saffron, Silph Co,
the Dojo and the gym trainers ask all 55 trainer questions. GI chapters are
taught in town; the drug and gene therapy lessons sit inside Silph Co. The
gene therapy deck is built from unofficial stand-in notes for GH201-408.

| Lesson | Spot | First-pass prize |
|---|---|---|
| S6.L01 Health Policy | Saffron City sign (29,14) | Super Potion |
| S6.L02 Why Regulate | Saffron Trainer Tips (54,25) | Great Ball |
| S6.L03 State Regulation | Saffron Pokemon Center, gentleman | Hyper Potion |
| S6.L04 Group Rules, COB | Saffron Mart, youngster | Full Heal |
| S6.L05 ERISA and COBRA | Copycat's house, her dad | Revive |
| S6.L06 HIPAA, Mandates | Saffron house, youngster | Ultra Ball |
| S6.L07 Taxes, HSAs, FSAs | Saffron Trainer Tips (18,30) | Max Repel |
| S6.L08 Drug Patents | Silph Co 2F floor sign | Super Repel |
| S6.L09 Rx Regulation | Silph Co 5F Pokemon report (25,15) | Max Potion |
| S6.L10 Gene Therapy Prices | Silph Co 11F, secretary | Full Restore |

## Where the Section 7 lessons are (Cinnabar, Medicaid)

Section 7 covers Routes 16 to 21, Seafoam, the Mansion and Cinnabar. Basics
and benefits sit on the bike-road routes; funding, managed care and rate
setting are taught on Cinnabar, mostly in the Pokemon Lab. Doduo, Seel, Grimer,
Koffing and Tangela carry the 15 wild questions (three each, lesson order).

| Lesson | Spot | First-pass prize |
|---|---|---|
| S7.L01 Medicaid Basics | Route 16 Cycling Road sign (33,11) | Hyper Potion |
| S7.L02 Benefits, Waivers | Route 18 sign (52,7) | Ultra Ball |
| S7.L03 FMAP, Funding | Cinnabar Island sign (12,3) | Max Repel |
| S7.L04 Managed Care | Cinnabar Pokemon Center, youngster | Revive |
| S7.L05 Rate Setting | Pokemon Lab, Meeting Room sign (12,5) | Full Heal |
| S7.L06 Loads, Withholds | Pokemon Lab, R and D Room sign (18,5) | Max Potion |
| S7.L07 MLR, Corridors | Cinnabar Mart, scientist | Max Revive |
| S7.L08 Risk Adj., ASOP 49 | Lab Research Room computer, after the bird e-mail | Full Restore |

## Where the Section 8 lessons are (Sevii Islands 1 to 3, ACA)

Viridian has almost no room, so the ACA is taught on One, Two and Three
Island, which open right after Blaine. Giovanni's gym is the ACA exam. Ponyta
and Exeggcute carry the first wild questions on the islands; Machoke, Arbok and
Marowak on Mt. Ember, Route 23 and Victory Road ask the later ones as review.
Route 22 counts as Section 8 only after the seventh badge, so the rival's first
fight there still asks Section 1 questions.

| Lesson | Spot | First-pass prize |
|---|---|---|
| S8.L01 ACA Early Reforms | One Island sign (14,13) | Max Potion |
| S8.L02 Rating Rules, EHB | One Island Pokemon Center, hiker | Ultra Ball |
| S8.L03 Exchanges, Metals | Kindle Road, Ember Spa sign (13,59) | Max Repel |
| S8.L04 The Three Rs | Ember Spa, old man | Max Revive |
| S8.L05 Subsidies, Mandates | Two Island sign (29,8) | Full Restore |
| S8.L06 Taxes, Waivers | Two Island Pokemon Center, kid | PP Up |
| S8.L07 Subsidy Math | Three Island Pokemon Center, rocker | Max Elixir |
| S8.L08 Silver Loading, RA | Three Island Mart, bug catcher | Rare Candy |

## Things that trip the builder

The builder stops with a `CardError` when text does not fit. What usually
causes it:

- A list with 5 items puts each note on the same line as its name, so notes
  must be a few words. A list footer is one line.
- Table cells are narrow. Give the label column more room with `widths: [3, 1]`.
- A memo card has to fit the quote, the flaw and the fix. Keep each to two lines.
- In a YAML flow map or table row, quote any text that has a comma:
  `{level: calc, text: "Run factor, loss ratio, average size"}`. Unquoted, YAML
  cuts the text at the comma and the build still passes.

## Size

Each card image costs roughly 3-4 KB of ROM after compression. The 95 lessons
of Sections 1 to 8 are 1,417 images and about 4.8 MB. Every `detail:` is one more
image, and a check question is one image per answer plus one. The ROM is
padded to 32 MB (`--pad-to 0xA000000` in the Makefile) and uses about 20.9 MB.

Lesson ids in `include/constants/lessons.h` follow the file names in
`content/`, so they shift when a file is added. Scripts use the `LESSON_*`
names and nothing saves an id, so that is harmless.
