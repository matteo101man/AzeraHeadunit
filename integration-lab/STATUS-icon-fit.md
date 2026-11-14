# Button icon fit refinement

Compared the existing K.K. Bossa home, settings and sources at the native
800x480 resolution. Native symbols had only ~24px of visible artwork on 70px
buttons, beside illustrated icons with ~44px visible artwork. The dark ink
also differed from the illustrated icons and button outlines.

`ui/action-icons.c` now sizes symbols by button height (40/48/64px canvas),
bringing hub symbols to ~38px visible bounds. It uses the button's softer blue
outline and warm ivory faces. Symbols and hub illustrations center on the
button face above its shadow. Touch rectangles and bounce timing are unchanged.

Built candidate: 629,760 bytes, 111 original-ROM-verified imports, SHA256
`224476aff0249182a6a41697961324f5373d32fe6d006822a07edefca46f600d`.
The ARM icon/animation/navigation suite passes. Original-ROM storage/UI proof
passes all 18 checks, including settings/source navigation, directory paging,
preview, status details and joined shutdown, without private exceptions.
Reviewed current settings/source renders and their source-frame hashes are in
`icon-fit/visual-validation.json`. Existing storage visual reviews, microphone
proof and whole-app package checkpoints refer to previous builds; the package
has not been refreshed. No car installation or physical screen test occurred.

## Material and compact-button refinement

The native speaker, clock/disc/info and display symbols now use the same soft
blue bodies, ivory faces and small highlights as the illustrated navigation.
This removes the solid speaker silhouette and the very thin empty display.
Action canvases are constrained to the button face with six pixels of padding,
including the short home-screen header controls. Existing bounce timing and
touch rectangles are retained.

Current candidate: 632,320 bytes, 111 original-ROM-verified imports, SHA256
`a6c8be4d66cbf32691ec7ffabc911aa4972e54e21f38cd8e326f9d41febefe18`.
All six ARM icon/navigation/animation groups pass. Original-ROM native UI
proof passes all 18 checks with no private exceptions. Reviewed the current
settings rendering at 800x480; its source and hashes are recorded in
`icon-fit/visual-validation.json`. Previous reviewed images are preserved under
`icon-fit/history/`. The sources.png at the top level is historical; only the
images in the current manifest are current. No physical screen test or package
refresh was performed.


## Illustrated settings and compact hub proportions

The five remaining settings glyphs now have antialiased illustrated counterparts
(sound, clock, display, information and wireless), using the navigation artwork's
blue outline, ivory faces and pale highlights. The microphone artwork remains.
Shared enabled controls reuse these assets at 32/40/56 pixels. The new artwork is
reproducible with `draw-settings-icons.py`, then `pack-aero-icons.py`; alpha is
premultiplied once and cached on CE without runtime image decoding.

Sources, Phone and Settings hub buttons are now 250x70 rather than 350x70,
centered on the same two column centers. Matching hit rectangles reject the new
column gaps. Footer, home scene and bounce timing are unchanged. This gives the
icons a more balanced relationship with the button face.

Current candidate: 727,040 bytes, 111 original-ROM-verified imports, SHA256
`62841f2602d73f47f5c43fa1b79f70fd43e6a3df7d263873c0b84b9aecf193c9`.
The seven ARM icon/cache/navigation/animation groups and 17 pen-input groups pass.
The unoptimized ARM fixture's cold-paint instruction allowance is now four
million instructions to accommodate the expanded artwork table; production
build optimization is unchanged. Original-ROM native UI passes all 18 checks,
with no private exceptions. Current home, sources and settings previews and
source hashes are recorded in `icon-fit/visual-validation.json`. Older reviews
are preserved in history. Full package checkpoints still refer to earlier
builds; no physical headunit installation occurred.

## Home-button proportions — November 14

The hub faces now match the home's 160x70 controls instead of stretching a
single icon across a 250px pill. Column centers remain unchanged, and the
visible faces and touch rectangles agree. Hub illustrations display at 64px;
the second packed resource size is now 64px so CE does not enlarge a smaller
bitmap. The two resource sets total 273,408 pixel bytes, 46,080 more than before.
No additional cache tier or per-frame decoding was added. Plain action symbols
now occupy 75% of their canvas, closer to the illustrated artwork's visible
bounds. Button materials, bounce cadence and navigation footer are retained.

Current executable: 772,608 bytes, 111 original-ROM-verified imports, SHA256
`528f02678c76c3ac7edad4149108ad366410d699b046ea09985c230a775618ad`.
The icon/cache/navigation/status ARM checks and exhaustive touch-layout checks
pass. The private CE probe taps the new USB button center; its previous x=500
coordinate correctly landed in the newly exposed gap. The generic lifecycle
probe also uses the new center. See the current native result and reviewed
images in `icon-fit/visual-validation.json` for final rendering evidence.
The final original-ROM run passed all 18 checks with no private exceptions;
home, settings and sources were visually inspected at 800x480 and archived.
Existing whole-package reports remain historical; no car installation occurred.
