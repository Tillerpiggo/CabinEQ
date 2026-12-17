# CabinEQ

A parametric EQ for headphones, as a VST3 plugin and a standalone app. CabinEQ System
loads the VST3 to EQ everything the Mac plays.

## Using it

- **Profiles** (left): one per pair of headphones, or however you like. Click to switch,
  double-click to rename, right-click to duplicate, export or delete. **+** makes a new one
  or imports an Equalizer APO / AutoEQ `ParametricEQ.txt` file. You can also drop those
  files on the window.
- **Graph**: click the 0 dB line to add a band and drag to shape it. Drag bands to move them
  (Cmd for fine), Shift-drag up and down to change their width (Shift works
  mid-drag too, to stop moving and start widening), double-click to
  turn one off, and right-click to delete it. Drag across empty space to select several.
  Delete, arrow keys and Cmd+A work too. Bands outside the view are off screen, not piled at the
  edge. Scroll (or pinch) anywhere on the graph to zoom in on the
  frequencies around the mouse, scroll sideways or Shift-scroll (or drag the frequency axis) to move
  along, and double-click the frequency axis to see 20 Hz to 20 kHz again. The - / + in the top right zooms the view's dB range
  (+/-3 to +/-60 dB), and so does dragging or scrolling on the dB axis; double-click the axis for
  +/-30 dB. It only changes what's shown, not how far bands can go. The band strip sets the shape (bell, shelves, cuts)
  and which ear it's for. **Both | L | R** at the strip's left, where the curve has its own, picks which ear new bands
  are for (B, L and R on the keyboard too): with L, bands you add are the left ear's, and the right ear's own bands are
  dimmed and can't be picked; bands for both ears can still be edited.
- **Layers** (`● Bands › ● Curve` in the top bar): two EQs, one after the other. A layer's dot turns it on
  or off, and its name picks it as the one the graph edits (Tab swaps). Both on, they stack: the bands
  play first, then the curve on top. On the graph, the bright line is always what you hear, and the dashed
  line is what the layer you're editing sits on. The curve's points sit on the bright line, so you drag
  the sound itself, and new points come out of the dashed line. Only the layer you're editing shows
  handles. Each layer keeps its own edits whether it's on or not. New profiles start with just the curve;
  imports and older profiles with just the bands. The curve:
  that add up, the EQ follows a smooth curve through points you place (a monotone cubic, so it never
  overshoots between them, and flat past the first and last). Drag a point out of the 0 dB line to
  add one. Anywhere else, drag a point to move it (Cmd for fine), or drag across empty space to
  select several (Shift adds to the selection) and then drag any of them to move them all together.
  Right-click deletes; arrow keys nudge; Delete and Cmd+A work too. Experimental: Shift-drag a point
  up or down to swing the points on one side of it about it, like a hinge (a point at the edge of the
  view follows the mouse, nearer ones move in proportion, and the point itself stays put). A point left
  of the middle of the graph swings the points to its left; one right of the middle, those to its right. The first time you switch, the curve starts out tracing your bands. Both are kept, so
  switching back loses nothing. The curve plays as a minimum-phase FIR filter, redesigned in the
  background as you drag and crossfaded in, so there's no added delay and no clicks.
  **Shape pads**: select three of the curve's points and two pads appear on the graph, for the middle one. On the
  Frequency pad, across moves it between the outer two, and up or down makes it higher in one ear than the other. On the
  Gain pad, up or down is its gain, and across makes it louder in the left ear or the right. Double-click a pad to make
  the ears the same again. A point is still one point, on the curve as drawn; each ear's curve goes through its own
  version of it, half the difference each way, and is drawn faintly (blue for left, orange for right).
  **Split L/R** (in the strip under the graph) lets you tweak each ear on top of the curve both
  ears get. Both | L | R (or the B, L and R keys) picks what you're editing: Both edits the shared
  curve, which moves both ears; L or R shows that ear's curve with the shared one dashed underneath,
  and you drag the ear's curve directly (what's stored is how far it is from the shared curve, so
  later edits to Both keep each ear's tweak). Turning Split off keeps the shared curve. Both
  ears share one minimum-phase filter for their average, and each ear's difference from it is a
  short linear-phase filter, so the timing between the ears is untouched (a plain filter per ear
  would shift it where they differ, and move low sounds sideways). That costs about 11 ms of delay
  while split, and differences between the ears are smoothed below about 200 Hz.
- **Band strip** (bottom): the selected band's exact values. Drag, scroll or double-click
  them to type.
- **Calibration** (the grid button in the top bar): a grid of positions that play pink noise
  bursts in reading order, through the EQ. Columns go from your left ear to your right. Rows set
  a sharp low cut: n rows draw n lines across 20 Hz to 20 kHz, evenly in octaves, cutting it into
  n + 1 sections, and each row's cut is one of those lines, lowest at the bottom (with 3 rows:
  about 112 Hz, 632 Hz and 3.6 kHz). Click a position to turn it on or off, and only those on play (drag across
  several to do the same to each); move them with the arrow keys (Shift+arrow adds the next one); with none on, or
  Play all, every one plays. **3D**, above the rows slider, adds a second layer behind the grid, the same rows and
  columns, quieter by **dB back** (-12 dB to start, 0 to -36) and played after the front one, so Cycle covers both.
  **Front** and **Back** pick which layer you see and click on; a faint ring shows where the other layer's playing. The rows slider runs up the side of the grid and the columns slider along the bottom. On the
  right are its own volume, a speed (0.5 to 64 bursts a second, 2.5 to start), an attack (how long each burst takes to reach full level: 0 to 200 ms, 4 ms to start; longer is softer), a release (how long each burst takes to
  fade out: 0 ms, which leaves just a tick, up to 3 s; 1.5 s to start), a depth (each row plays that many times before the next row does, a level louder each time),
  Sine on the row under the volume (each dot a sine wave rather than noise, its level falling away up the spectrum at the Top line's rate, -4.5 dB an octave as it comes, level with what it was at 100 Hz, its frequency by its height: the band pass becomes Range, its two thumbs the frequencies at the bottom and the top of the field, and the slope, top line, Top and Width go; Shift-click a dot on the grid to turn just that one from noise into a sine, or with Sine on from a sine into noise, and again to turn it back; Shift-drag a dot up or down to set its own level, 6 dB at a time from +12 down to -48, each level its own colour with the dB over the dot),
  Noise beside Sine (right before each sine tone, a burst of noise across the whole range, the band pass's two thumbs, in the same place, the tone half a turn later; the repeats repeat the tone alone, without the noise),
  Sine dB under them (the sine tones' peaks against the noise's, 24 dB up or down, 0 to start),
  While a chord's playing on the grid, adding or dragging a band on the EQ graph (or a point of its curve) beeps a sine over and over at that band's frequency, panned where the chord is, following it as it moves, eight to a turn, till it's let go (with 1k on, 1k's tones play instead).
  **Inv** (beside Speed, on the grid): half a turn after each band of noise, everything but that band plays, the spectrum below it and above it together, as loud and with the same attack and release, so the band and what it leaves alternate.
  **Sine rel** (under Release) makes the sine tones fade out that many times slower than the noise, x 1 (the same) to x 20.
  The last button in that row goes round **Hit**, **Held** and **Beep** with each click, Held to start. Beep: on the grid the sine beeps over and over, eight to a turn, on the last dot hit, while the noise is hit at the usual speed under it, neither waiting for the other. Held: on the grid the sine isn't hit again each turn but sounds steadily, moving to each dot in its turn, with only the noise hit under it each time (with Once, only at a cycle's start); with Chord on as well, a column's picked sines all sound steadily together, each its own tone, and a dot added or taken away is heard at once, the noise still hit under them each turn. With Hit, the sine's hit each turn as before.
  Chord at the end of that row (on the grid, the picked sine tones in one column all at once, in the turn of the topmost of them, rather than one after another),
  x3 on the Side pan row (with Noise on, the noise before a sine tone as three hits in quick succession: a little to its left, where it is, a little to its right, the one past the field's edge left out; Side pan is how far to either side, 1 to 50% of the field's width, 10% to start, and Side gap how long from one hit to the next, 10 to 500 ms, 80 to start),
  x5 on the Side gap row (with Noise on, the noise before a sine tone as five bursts at once, evenly across the field from the far left to the far right, in x3's place),
  Glide under those (On at its right: on the grid, with two dots picked, or of more the first and the last, one sine tone that never stops, with no attack, sliding from one dot to the other and back, its pitch, its place across and its level, while at each turn, the Speed's, a burst of noise across the band pass plays under it where it is; the slider is how long one crossing takes, 0.1 to 30 s, 3 to start; Glide gap under it adds a second sine gliding along with the first, that many octaves above it, up to 2, with 0 the one alone),
  1k on the 1k pan row (while you add or drag a band, or a point of the curve, on the EQ graph, and only then, a 1000 Hz tone, noise across the band pass, a tone at its frequency, and noise again, round and round at the Speed, all at the place across the 1k pan slider says; let go and it stops),
  -4.5 beside the volume (click to go round -4.5, -3 and 0 dB an octave: the first two set the slope and the top line, both at once, for the noise and the sine tones alike, and 0 is white noise rather than pink, level with it at 1000 Hz, and every sine tone as loud as the next; it shows which it's on),
  Ear on the Sine dB row (the sine tones' levels turned by the equal-loudness contour, Fletcher-Munson as ISO 226 has it, upside down, for how loud they're playing: what the ear hears less of is turned down, the bass most of all and more so the quieter the volume, 1000 Hz staying as it is, with full volume taken as 90 phons),
  Once beside Noise (the noise only before the first sine tone of each cycle, not before every one),
  x8 beside Once (each sine tone over and over through its turn, eight times as fast as the turns, and the noise, come),
  Rev beside the depth (its levels loudest first, down to the floor, rather than up from it),
  repeats (how many times the row plays at each of those levels before going up one), On each (Dot, Row, Col, Cycle, Path, which on the grid plays the dots, or the picked ones, along the shortest way through them all, there and back, the ends once each way, or Picked, an order laid over the grid: each click adds that dot to the end of it, any dot as often as you like (left, centre left, centre, right, centre right, centre), its places shown under it, and it plays round and round; right-click a dot to take it out entirely, Delete (or Play all) to clear them all: what the depth and
  repeats work on. Dot takes each dot through every level before the next dot; Row, the default, each row; Col goes down each column in turn instead, taking each column through every level before the next (on the graph, a column is one pan step down every spot); Cycle plays every dot at one level, then every dot at the next), and a floor: how far below the volume the quietest level is (-20 dB to start), with the rest climbing evenly from there to the volume. On the graph, each spot (across its pan steps) is a row. Hiding it stops the sound.
  **2 x 2**, beside the columns slider, makes each dot the centre of a 2 x 2 whose four points play in turn. The dots sit at those true centres, the shaded band round the field is the padding that keeps the 2 x 2s on it, and the playing dot shows its four corners, the one sounding lit. Rows and columns
  still set how many there are, and **Size** sets how big each is, independently: the positions spread so the outermost
  2 x 2s always touch the field's edges. A dot is still one unit, so a repeat plays all four points again, and
  Depth, On each and picking dots all work on whole 2 x 2s. Their points use plain low cuts, not Auto's bands.
- **Calibration, Symmetry** (beside Drag): four dots in a rectangle centred on the middle of the soundstage, played in
  turn like four positions picked on the grid (the volume, speed, Hold, Depth and the rest work as there). Drag any dot,
  pressing anywhere on the field to take the nearest, and the other three follow, mirrored left to right and top to
  bottom, live as it plays; the arrow keys widen or narrow it and make it taller or shorter (Shift for small steps). Its
  size is kept separately from Drag's square. **Slow** (at the bottom of the left column, in every group) plays the
  dots, all but the line's, at a quarter of the speed, each taking four turns, with a release **x release** times as long; the
  line's dot plays as it did. **Line hits** (under Slow) is how many times the line's dot hits each cycle, one after
  another, a step further each time; its Step is the share of the line's own length it crosses each cycle (once round the dots), however long
  the line and however many hits, up to 100%, the whole line in a cycle, rounded to a whole number of equal steps so the dot always lands on both ends. **Corners** (Line only) puts four dots round the line instead of its two ends, one above and one below each end: its upright edges stay upright and the other two lean as the line does. Drag a corner for how far they are from the line; each plays as loud as its end, so Alt-dragging an end sets its two corners too. The line's dot plays before each corner in turn: line, corner, line, the next corner. **Per dot** (under it) has the line's dot hit on every turn, at a steady tempo, with one of the dots
  hitting along with every so many of its hits (as many as line hits), at the same moment. **3D** (in 1 group's column) plays its dots louder for one round, then
  quieter for three, by **dB 3D** either way, over and over; the line's dot plays and moves every round all the same.
  1 group's rectangle can also go anywhere: drag inside it, away from its
  corners, to move it; a corner, or outside it, still resizes it, about its own middle. With 1 group, the two sliders in the left column set how many dots run
  along its top and bottom (**top**) and up its sides (**side**), the corners counted, 2 to 8 each: 2 and 2 is just
  the corners. They play row by row from the top, left to right. **Nearest** (under them) plays only the three dots in the top and bottom
  rows nearest where the line's dot is across, following it as it moves; the sides between always play, and
  the rest show faint. Each cycle goes along the top row's three, the line's dot, then the rows below, the columns fixed
  for the cycle by where that dot plays. **Parallel** (under Nearest) puts the dots along two lines either side of
  the straight line instead of round the rectangle: each as long as the line, **gap** away from it, turning and
  moving with it, with as many dots as **top**. Each cycle plays the three on one nearest the line's dot, the line's
  dot, then the three on the other; a dot off the field is silent. It needs the line on. **2 groups** (beside **1 group**, at the field's left) makes it two groups
  of four instead: a rectangle you put anywhere on the left (drag inside it to move it, a corner to resize it from the
  opposite one, or the arrow keys to move it) and its mirror image on the right, across the middle. They play in
  mirrored pairs, each dot then its twin, so On each's Row is a pair. **Radial** puts 3 to 8 dots (**Radial** slider
  under the field, 6 to start) evenly round a circle about the middle, as far across as up on the field: drag any dot
  and the ring turns and grows or shrinks to keep it under the mouse, or use the arrow keys (left and right turn it, up
  and down resize it). They play round the circle in turn, clockwise. In **Line only**, **Travel** moves the whole line along a path, keeping its length and tilt: **% path** further each cycle (down to 0.1%, for a slow glide), back and forth; drag the dashed path's two ends to put it anywhere. **Circle only** (under Line only) is just a circle with a dot going round it, a step each hit, and nothing else; its Travel, on to start, moves the whole circle along the same kind of path. **Square** has Travel too, on to start: the whole rectangle, its corners and its dot, along the path. **5 dots** (third, above 1 group) is a rectangle anywhere, any shape, with a dot at its centre: top left, top right, then on the centre's spot a louder dot, the centre itself (one cycle, a rest in its place the next) and a quieter dot (louder and quieter by **dB spread**), bottom left, bottom right; drag inside it to move it, a corner to resize it, and **dB centre** sets the centre against the corners. **Square** (first, above 1 group) is just the line's rectangle on its own, with no other four dots: its corners
  play, then its dot a step further round its edge, as Square under Line does; drag inside it to move it, a corner to
  resize it. **Line only** (under it) is just the line: its two ends play, then its dot a step further along it,
  back and forth, as Line's does. Drag an end to move it, the line to move all of it (Shift to tilt it), and Alt-drag
  an end up or down to set how loud it is; both the end and the dot passing it play at that level. **Box** is four corners anywhere, with a level
  line through its middle that stops inside its sides by **Padding** (under the field, 20% of its width each side to
  start): drag a corner to resize it from the opposite one, drag inside it to move it, or use the arrow keys. The
  corners play, then the line's dot steps across as Line's does (Step, depth and the rest as there); the line follows
  the box, so its own Line, Circle, Across and Mirror buttons are hidden; in their place, a slider sets how loud the
  corners play next to the line's dot (-30 to +12 dB, double-click for the same level), and another sets the line's
  dot's own level the same way. **3D** (under + Centre) adds a second box behind the first, inside it to start: drag
  its corners and inside it on their own (the arrows move whichever box you dragged last). The front's four play,
  then the back's, then the line's dot; turning it on makes the front louder than the line (+3 dB) and the back
  quieter (-6 dB) if they weren't already, each with its own slider. **Line** (under those, with any of the three)
  adds one more dot on the centre line: it plays once a cycle, after the others, then moves a step up or down,
  back and forth between the line's two ends, which you drag along the centre line. **Step** (under the field) is
  how far it moves each cycle: 1% to 25% of the field's height, 5% to start. Beside it, **dB dots** sets how loud the shape's dots (the rectangle's, the pairs', the ring's) play next to
  the line's dot and the centre, the same way. **dB line**, beside it, sets the line's dot's own level, -30 to +12 dB (double-click
  for 0 dB), on top of any depth from Alt-dragging; in Box it's under the corners' level. **Zigzag**, after Square on the line's shape button, is a zigzag between the line's ends, its corners in two rows,
  one either side of it (Teeth and Swing shape it, as the wave's). Its dot goes along its edges, Step further each
  cycle (a distance along the edges, so a wide zigzag takes longer), back and forth from end to end. Each row has its
  own level, shown by its first corner: Alt-drag any corner up or down to set its row's; along an edge the dot fades
  from the one to the other. **Straight / Circle / Wave / Square / Zigzag** (under Line) picks the line's shape,
  going round each in turn. **Square** is a rectangle anywhere, any shape: drag inside it to move it, a corner to resize
  it from the opposite one. Each cycle its four corners play in reading order, then its dot, which goes clockwise round
  its edge from the top's middle, Step a share of the way round each time; + Centre is its middle, and Mirror plays a
  twin of each, off the middle. **Wave** is a square wave along the line between its ends: out to one side, along, across to the other,
  and so on. Its dot plays at the next corner each cycle, back and forth, so Step isn't used. **Teeth** (1 to 8, each a
  full wave, 3 to start) and **Swing** (how far out either side, 1% to 40% of the field, 10% to start) are under the
  field. The line's ends, tilt, depth, Across and Mirror all work as for the straight line. **Across** (under Line) puts the line on
  the horizontal centre line instead, its dot going left and right, by the same share of the width. Drag the line
  itself to move it anywhere, its length kept. Drag an end to put it anywhere, the other end staying put, so the line
  lengthens, shortens or turns about it (snapping gently to upright or level); the dot goes between the two.
  Shift-drag the line or an end to tilt it about its middle, a quarter turn either way, snapping gently (within 4
  degrees) to upright or level; double-click it to straighten it. Alt-drag an end up to push it forward (louder) or
  down to push it back (quieter), 1 dB every 8 pixels, or the line to push both: its dot fades between the two as it
  goes, each end showing how far it's pushed. The depth counts toward the line's length (18 dB to a field width, as
  Drag's 3D line has it), and Step is a distance along it in all three, so a short line pushed far back still crosses
  slowly, and one with both ends in one place still goes back and forth in depth alone. **Circle** (under Line) puts a circle there instead,
  centred on the middle to start: its dot goes clockwise round it from the top, **Step** now a share of a full turn
  each cycle (5% is 18 degrees). Drag its centre to move it and its edge to resize it; its reach is the same share of
  the field across and up. Drag inside it, or its centre, to move it anywhere. Alt-drag it to tilt it in depth, like
  turning a disc: up turns its top toward you, right its right side, up to 80 degrees each way, snapping gently to
  flat (double-click it to lay it flat again). Nearer is louder, 18 dB to a field width, and it's drawn as it would
  look, its near side brighter. **Mirror** (under those) adds a second line, or circle, the first's mirror image across
  the middle, drawn fainter: it follows the first, and its dot plays straight after the first's, at the same place on
  it and as near or far. Turning it on moves the first off the middle if it's there, so the two aren't on top of each
  other. The shape's own dots (and centres) still play as before. **Outside** (under Radial) cycles which
  dots play: the shape's outside ones, those and its centre too (**+ Centre**), or just its centre (**Centre**, the
  outside ones then faint but still there to shape it). The centre is the middle of the field (with Circle on, the
  circle's centre, wherever it is), or with two groups, each group's middle, mirrored. Centres play after the outside dots, and the line's dot after them.
- **Calibration, Drag mode** (the panel's third mode): like the grid, but instead of fixed rows and columns there's
  one square of dots, 2 x 2 or 3 x 3, that you put where you like. Across the field is from your left ear to your
  right, and up it is the low cut, from none at the bottom (20 Hz) to 20 kHz at the top. Drag the square to move it
  (or click elsewhere on the field to bring it there; the arrow keys nudge it), and drag its bottom right corner to
  resize it about its centre. Its dots play in reading order.
  With a 2 x 2 or 3 x 3, **Path** makes the square travel back and forth along a line while it plays. Drag on the
  field to draw the line, drag its ends, or nudge it with the arrow keys. **Travel** is its constant speed (0.02 to 2
  field widths a second, 0.25 to start), so a longer line takes longer. Its bursts play wherever the square has got
  to; with Hold, all its dots glide along together. Turn Path off to leave the square there, and to resize it.
  **Level** pushes the shape forward (louder) or back (quieter), -24 to +12 dB: use its slider, or Shift-drag on the
  field, up for forward, 1 dB every 8 pixels. With Path on it becomes **Start** and **End**: Shift-drag an end to set
  that end, or anywhere else to push both, and the square fades evenly between them as it travels. The level counts
  as a third dimension of the line, 18 dB to a field width, so a bigger difference makes the trip longer at the same
  **Travel** speed, and a line with both ends in one place still travels through its level.
  **3D**, beside the sizes, is instead a straight line of three dots, its two ends and its middle, that turns about
  in three dimensions. Drag the field around it to turn it like a trackball (Alt+arrows turn it a step), drag the
  line to move it, and drag an end to move that end (the other mirrors it round the middle, as near you as it was).
  Where each dot is on the field is where it plays; how far it's turned toward you is how loud, 18 dB louder for a
  whole field's width nearer (and quieter away), so the middle is always as loud. Nearer dots are drawn bigger, and
  each end shows its dB. Double-click to lay it flat again.
  **3D**, beside the sizes, is instead a straight line of three dots, its two ends and its middle, that turns about
  in three dimensions. Drag the field around it to turn it like a trackball (Alt+arrows turn it a step), drag the
  line to move it, and drag an end to move that end (the other mirrors it round the middle, as near you as it was).
  Where each dot is on the field is where it plays; how far it's turned toward you is how loud, 18 dB louder for a
  whole field's width nearer (and quieter away), so the middle is always as loud. Nearer dots are drawn bigger, and
  each end shows its dB. Double-click to lay it flat again.
- **Calibration, Bands mode** (after Checker): just bands of noise. **Range** (two thumbs) is where the bands are cut from, the whole spectrum to start; narrowed, what's below it and above it is the context: those two bands of noise, cut as sharply, hit together **Context** times a second (4 to start, 0 for off, up to 30) in their own time whatever the Speed is, fading by **Ctx rel** (the usual Release) while the bands have **Band rel**. The field is the spectrum, the bands stacked in their range and the context greyed. The spectrum, 20 Hz to 20 kHz, is cut into **Bands** equal slices (2 to 48, 10 to start, each as many octaves as the others), and each is played in its turn from the top one down, in the middle, at the usual Speed, sharply cut at its edges with nothing made up for its width. They have a **Release** of their own, 2 s to start (50 ms to 10 s), so each rings on over the ones after it. The field shows the bands stacked, the one that last played lit. The controls are just Volume, Bands, Speed, Attack and that Release. **Band dB** is the bands' level against the context's (-30 to +12). Drag between the Range's two thumbs to move both its ends together. **Columns** (1 to 16) plays each band at that many places spread from the far left to the far right, all at once, each with noise of its own; with more than one, Pan is just the context's. The field is then a grid, bands by columns: drag in it to draw an **area**, cells turned on or off as the drag crosses them, any shape, and every turn the whole area plays at once instead of the bands in their turn (cells one over another in a column are one band). **Area** picks among eight, A to H, each with cells of its own, to switch between; **Clear** empties the one picked. Shift-drag in the field moves the range whole. **Depth** steps the bands' level a cycle at a time (an area's every turn; undrawn, each time through the bands), from the **Floor** up to full, or down with **Rev**, while the context stays as loud as it was. **Pan** moves the bands and their context together across from left to right, the middle to start.
- **Calibration, Checker's Alt** (the button beside **Flip**, on to start): just the board, all of it at once, with no context noise at all: the squares that are on one turn, the others the next, turn about, at the Speed, each ringing for the **Release**. Flip, Context, Null and Together do nothing while it's on; Pans and Pan delay still do.
- **Calibration, Checker's Null** (the button beside **Context**, on to start): there's no noise across the spectrum before the squares any more. Instead, while a square plays (or with Col a column's, with Row a row's, with both the board's), the rest of its pannings' spectrum, the rows where it isn't, is hit over and over as the context, **Context** times a second (4 to start, 0 off, up to 30) in its own time whatever the Speed is, cut as sharply as the squares, all its pannings at once. Off, it's the noise before each turn as below.
- **Calibration, Checker mode** (after Line): a board of squares of noise, across by pan and up by frequency
  (20 Hz at the bottom to 20 kHz at the top, each row as many octaves). **Rows** and **Columns** (1 to 24 each)
  set the board, which starts as a checker pattern (and goes back to it when you resize it); click a square to turn
  it on or off, or drag to turn the ones you cross the same way. The field is **Pans** pannings across (up to 96,
  one a column to start and again whenever you change the columns, never fewer than the columns; set it higher for more in each square), each with a noise of its own, so a square is filled by as many as fall
  in its column. Each cycle is two turns at the panel's Speed: first noise across the whole spectrum at every
  panning whose column has a square on (with **+2**, beside Pan delay and off to start, also the one panning either side of those), then the board, each panning's noise cut sharply (48 dB an octave) to the
  rows that are on in its column, all at once. **Pan delay** (0 to 100 ms, 10 to start) is how long after each
  panning the next to its right starts, in both turns; a turn lasts until its last panning has started, and the next comes the usual wait after that, so a long delay stretches the cycle and nothing is cut off. By default the squares that are on play one at a time, as the grid's dots go: in reading order from the top left, each after noise across the spectrum at its own pannings; the one whose turn it is is outlined. **Col** and **Row** (two on/off buttons on the bottom row, Together) change that: Col plays a column's squares together, the columns in turn from the left; Row plays a row's together, the rows in turn from the top; both on plays the whole board at once. **Flip** (off to start; unless it's the whole board, counting times through the board) swaps the squares that are on with the ones that are off after every so many boards, and back after as many more; the board shows what's playing. **Depth** and **Floor** work a cycle at a time: with a depth above 1, each cycle (a board, or with 1x1 once through its squares) plays a level louder, from the floor up to the volume, the noise before a square at the same level as the square (Rev for loudest first). Nothing is made up for a band's width, so a square is that
  slice of the noise before it, and all the pannings together are as loud as one burst. The controls column shows
  only Volume (and the slope button), Rows, Columns, Pans, Pan delay, Flip, Speed, Attack, Release, Depth and Floor; the Band pass
  doesn't apply here.
- **Calibration, Line mode** (after Drag): draw a straight line on the same field (across is pan, up is frequency:
  the bottom of the field is **Range**'s left thumb, the top its right, spaced by Heights). Drag anywhere to draw a
  new one, drag either end to move it, drag the line to move all of it, or nudge it with the arrow keys. A sine
  glides back and forth along it, always sounding, there and back in the **Cycle** time (0.5 to 60 s, 8 s to start;
  double-click for it), a slider in the controls column, and a noise burst across the range plays under it, at its pan, at the panel's speed,
  attack and release. **Tri**, **Square** and **Circle** (beside the field, under Line) make it a triangle, a square or a circle the point goes round instead, once a Cycle: regular as it's drawn, centred where the line's middle is, with one marked corner (on the circle, the point it starts from; dragging it sets the circle's size). Drag that corner to turn and resize the shape about its centre (Shift for upright), drag inside it or on its edges to move it, and drag on empty field to start a new one growing out from there. The End level is the marked corner's and the Start level the opposite side's, faded between them across the shape. **Glide gap** adds a second sine that many octaves above. **Position** (under Cycle) follows the point through its cycle, 0 to 100%, and dragging it puts the point anywhere; **Pause** beside it stops the point where it is, still sounding, until it's clicked again. The big **Sine / Noise** button (beside the field, under the shapes) switches what glides, showing which it is now: Noise glides a steady band of noise along the line instead of the sine: **Band** octaves wide (0.05 to 6, 1 to start) about where the sine would be, cut sharply at both edges, that slice of the noise with nothing made up for its width; Sine dB sets how loud it is. The controls column shows only
  what this mode uses: Volume (and the slope button), Sine dB (and Ear), Cycle, Glide gap, Speed, Attack, Release and
  Range. With Hold, it's one steady noise gliding along the line instead.
  Each end of the line has a level (-24 to +12 dB, 0 to start), faded evenly in dB along the line, held or not: set them with the **Start** and **End** sliders beside the field, or Alt-drag an end on the
  field up to push it forward (louder) or down to push it back (quieter), 1 dB every 8 pixels. Alt-dragging the
  line pushes both ends together. Hold Shift while dragging an end to snap the line level or upright, or while dragging the line to move it only across or only up and down. A louder end is drawn bigger, with its level beside it. Double-click a slider for 0 dB.
- **Calibration, Range mode** (the panel's fifth mode): choose a range with the two-thumb Range slider (100 Hz to
  10 kHz to start). It's split into a bottom, a middle and a top, each a sharp band (48 dB an octave at both
  edges), so everything plays inside the range; the Middle slider is how much of the range, in octaves, the middle
  takes (50% to start, in the middle of it), with the top and bottom sharing the rest. They play top, middle, bottom,
  round and round, drawn on the left as tall as their shares with the one playing lit. Panning is optional: Pan and
  Pan steps (shared with On graph) play each band at that many positions across the pan range, left to right, before
  the next. The noise is the panel's Slope and Top line (-4.5 dB an octave each, to start); depth, repeats and the
  band pass work as everywhere else, and Heights, Pin and Top don't apply.
- **Calibration, Guided mode** (experimental; the panel's fourth mode): a search that gives you one change to the
  curve at a time, and judges it on a whole arrangement of sounds: left and right, low and high, far and near, all
  at once. (It never plays one of those by itself: a change that straightens the height can squash the depth, and
  you'd not hear it.)
  - **Before you start**, choose the high-frequency bias: how much the curve's points bunch towards the top. A point
    a fraction t of the way along is 1 - (1 - t)^bias of the way from 20 Hz to 20 kHz, in octaves. 1 is evenly spaced
    (20, 112, 632, 3.6k, 20k); 1.5, the default, is 20, 225, 1.7k, 8.4k, 20k; 2 is more so. Play then redraws your
    curve through those 5 points (each ear's curve as close as 5 points allow; it's one undo step). A search keeps
    its bias; Start over ends it, so you can choose again.
  - **Each turn plays a box of sounds**: two layers across (pan: left and right), two up (the low cut: the grid's
    bottom and top rows', about 112 Hz and 3.6 kHz) and two deep (level: the floor, and the volume), so its eight
    corners. It's read like a book, round and round: the near side first, along its top row from left to right and
    then its bottom row, and then the far side the same way; each sound 2, 4 or 8 times (4 to start) before the
    next. That's the order every turn. A drawing of the box shows where each sound should seem to be (what to aim
    for, not a measurement): what's far is smaller, and the one that's playing lights up and is named under it
    ("High, left, near").
  - **One thing to listen for**, every turn: "Make the whole arrangement larger and more consistent. Listen for
    compression, collapse, or distortion anywhere in the arrangement."
  - **Listen first**: the first time the box comes up, and the first time it has twelve sounds, it plays once
    through before the pad does anything.
  - **Then drag the pad**. It makes two changes at once, named under the instructions, by up to the range (+/-30 dB
    to start) each way from the middle, which is no change. You hear it, and see it on the graph. **Hear start**
    plays the setting the turn began with, without losing where the dot is.
  - **Let go**, and it all plays once through with your choice. Then say whether it's **Better**, or **Skip** it.
  - **A better one is checked** twice, on the whole arrangement both times: the same sounds in another order (down
    each side's columns, not along its rows), and then with more positions (a layer between two of the box's sides,
    where the turn hadn't one). Each check plays
    with the starting setting (BEFORE), then your change (AFTER), until you answer Better, Same or Worse. It's kept
    only if it's worse on neither. A turn is one undo step; a change that isn't kept is undone.

  What comes next depends on what happened. A kept change at the pad's edge gets the same pad and sounds again,
  recentred, to go further. Any other kept change gets a pad whose across is that change (left undoes it, right goes
  on) and whose up is whichever change has been tried least, with the first taken out of it; after two of those
  running, it's back to the list. Anything not kept moves on down the list: neighbouring points together, each point
  with its difference between the ears, and neighbouring differences, from the highest point to the lowest.

  A pass is everything on the list, once. After a pass with nothing kept, the box gets a layer between two of its
  sides: three layers of one dimension (across, up and deep taking it in turn) and so twelve sounds, with the corners
  always there, and still in reading order (a third column, a third row, or a third side between the other two). At first the layer's halfway; after another pass with nothing kept, it's nearer one side or the
  other as well. Only after that does the range halve (30, 15, 7.5, 3.75 dB), and after the smallest, the points
  double (5, 9, 17), keeping the ones there were, and it starts on them at +/-15 dB. Speed, Attack, Release, Volume
  and Floor (the level of the box's far side) are the panel's own sliders. Everything tried, and what
  you answered, is written to a file in `~/Library/Application Support/CabinEQ/Guided calibration` (the Log
  button shows it). The search is `GuidedSearch.h`, which knows nothing of audio; `GuidedCalibrationView.h` joins
  it to the curve and the player.
- **Calibration, the grid turned** (the bar under the rows slider, in degrees): turns the grid's dots about the middle
  of the field, clockwise, and each plays where it's turned to, its pan and its height both, the grid shrunk just
  enough, if at all, to stay on the field. It's turned as it's seen, with the field as wide for its height as it's drawn, so its
  right angles stay right angles and its rows and columns keep their spacing. The grid's still drawn square, to pick dots on; marks over it
  show where each plays, the one that's playing lit. Turned, every dot has a low cut of its own, not its row's band.
  Not with 2 x 2 or Constant. Double-click for 0.
- **Calibration, 3 points mode** (the panel's last mode): three sounds at a time, a line's two ends and the point
  halfway along it, played an end, the middle, the other end, the middle, round and round. The line isn't drawn: you
  listen for whether the middle one sits on the straight line between the other two, halfway along, and put right
  what you hear on the curve yourself. **Next** goes on to the next line (and **Back** to the one before); **Show**
  names the line's three points (across and up from -1 to 1, and near, mid or far), and **Mirror** plays the line's
  mirror image on the right instead, as each line stands for both. The lines are chosen by `FreeLineTests.h`, a model
  of how the heard space is warped (alike at points within 0.45 of half the stage's width of each other, growing with
  depth, mirrored left to right, with any slide, turn, stretch or skew of the whole space costing nothing): from 790
  candidate lines it takes, 50 times, the one whose passing leaves the least expected distortion in the whole space
  given the ones before it, so the first n are an n-line list. The header says how much is expected to be left once a
  line and all before it pass: 50% after 10, 27% after 20, 17% after 30, 10% after all 50 (the model's expectation,
  not a measurement). The stage is from 10% to 90% across and up, and 12 dB deep (nearer is louder). After the last
  line it's the first again, another round, since putting one right can bend the ones before it; a round that needs
  nothing put right is the proof. It's `ThreePointView.h`.
  **Triangles** (in 3 points mode, on to start) plays six triangles instead of the lines, each as six points: a
  corner, the middle of the side after it, the next corner, and so on, round and round. A triangle passes when every
  side's middle is heard on its side, halfway between its two corners (the three middles then make a half-size,
  upside-down copy of it); put right one side at a time till all three pass together. They're large, most mix depths
  (a side from near to far has its middle at mid depth), and the header says how much distortion is expected to be
  left once each passes: 81, 64, 52, 42, 34 and 28%. Show gives their corners and middles; Mirror and the rounds
  work as for the lines.
- **Calibration, Triangle mode** (after 3 points): a triangle on the field (across is pan, up is height), played as
  six points clockwise, round and round: a corner, the middle of the edge after it, the next corner, and so on. Its
  sides are equal on the field. Drag inside it to move it; drag a corner to resize and turn it, the corner following
  the mouse about the triangle's middle. **Alt-drag** tilts it in depth: up brings its top toward
  you, right its right (to about 80 degrees, snapping to flat; double-click lays it flat). Tilted, it's narrower or
  shorter on the field, and what's nearer is louder (18 dB a field) and drawn bigger. The point that's playing lights up. Where it is, its size and its turn are
  kept. **Tetrahedron** adds a fourth corner behind the triangle's middle (its slider says how far: 1 to 18 dB
  quieter, 6 to start), and so three more faces, each one of the triangle's edges and the fourth corner. Each face
  plays as the triangle does, its three corners and the middles of its edges: the triangle, then the three behind it,
  24 hits a round. Flat, the fourth corner's straight behind the middle; tilted, it's off to the side as well. **Click a line** (an edge) to turn it off, or
  on again: with some off, only the lines that are on play, one after another, each an end, its middle and its other
  end (a corner two lines share plays once between them), and they're drawn brighter, the rest faint. Turning the last
  one off turns them all on. It's `TriangleView.h`.
- **Calibration, Angle mode** (after Triangle): a right angle on the field, two straight legs square to each other, each
  with 2 to 16 points (**a leg**, 6 to start; its end and the corner among them, the corner shared). They bunch toward the corner (the slider beside it: 2 to start, even at 1, up to 4): a point a fraction t of the way out by count is t to that power of the way along the leg. It
  plays from the first leg's end in to the corner, out along the second to its end, and back again. Drag the corner (or
  a leg) to move it; drag a leg's end to turn it and set that leg's length, the end following the mouse and the other
  leg staying square to it. It's a right angle as it's drawn, whatever shape the field is. **Alt-drag** tilts it in depth, as the triangle: up brings what's above the corner toward you, right what's right of it; what's nearer is louder (18 dB a field height) and drawn bigger, and double-click lays it flat. The point that's playing
  lights up, and it's all kept. It has the same Streams controls as Triangle. It's `RightAngleView.h`.
- **Calibration, Finder mode** (after Angle): a frequency finder. Five sine tones round a centre frequency, evenly spaced
  in log frequency (the same ratio from each to the next), all in the middle. It plays the top one, the bottom one, the
  one below the top, the one above the bottom, then the centre, round and round. Centre and Spacing (octaves from each
  tone to the next) are under the view; how fast and how loud are the panel's Speed and Volume. The Depth, Repeats and Floor work on
  it too: the whole round at each level, or on each Dot, every tone at each level before the next.
- **Bands on a sine**: while the calibration's playing sines (Sine, a Shift-clicked dot, or the Finder), pulling a new band
  out of the 0 dB line near one of them adds two narrow bands exactly on that sine instead, one for each ear. Dragging
  left moves the balance to the left ear and right to the right (one up as the other goes down), and up and down moves
  both together; they stay on the sine's frequency. Dragging either of such a pair later works the same way while that
  sine's playing.
- **Calibration, how 3 points and Triangle sound** (a row of controls in both): **Streams** (on to start) gives each
  point a noise and a filter of its own that never stop, so the filter's always settled, and the sequence only opens
  a smooth window on each in turn: up in the Attack's time (half the window at most) and smoothly down over the rest of it. Inside its band a point measures the same at 4 a second as at
  128; very fast, the short windows spread some sound just outside the band (less with more overlap), which the
  bursts, with their longer release, do less. The windows' length is the **overlap**, in
  turns (1 to 4, 2 to start): at 1 a point ends as the next begins, at 2 each fades out as the next fades in. It's as
  loud on average at any overlap. Release doesn't apply. **Frozen** has a point play the same stretch of
  noise every time its window opens. **Flutter** plays every point at once, each swelling and fading at a rate of its
  own (3.1 to 17.3 times a second, none a simple multiple of another), so they're heard apart without taking turns;
  Speed does nothing to it. With Streams off, each hit is a burst as in the other modes.
- **Calibration heights** (the Heights buttons beside the modes): how the low cuts are spaced between 20 Hz and
  20 kHz, wherever they come from a height: the grid's rows, up Drag mode's field, and the guided arrangements.
  **Log**, the default, is even in octaves (three rows: about 112 Hz, 632 Hz and 3.6 kHz). **Hz** is even in Hz
  (5, 10 and 15 kHz: nearly everything's high). **Mel** is even in mels, roughly how pitch is heard, and between the
  two (about 970 Hz, 3.2 kHz and 8.2 kHz). On the graph you put the spots where you like, so it does nothing there.
  **Pin**, beside them, opens a Bottom and a Top frequency (100 Hz and 10 kHz to start) and a switch to pin the
  heights to them: the bottom row is then exactly the bottom frequency and the top row exactly the top one, with the
  rest spaced between as Log, Mel or Hz says (a single row is halfway). Drag mode's field runs from one to the other,
  and so do the guided heights. Unpinned, they're spread between 20 Hz and 20 kHz with room left at both ends.
- **Calibration band pass** (the two-thumb slider at the bottom of the panel): a band pass on top of whatever the
  calibration's playing, in every mode: the left thumb is a sharp low cut and the right a sharp low-pass, 48 dB an
  octave each, from 20 Hz to 20 kHz. All the way out at either end is off, as they start; the text beside it says
  what's passing. Levels aren't made up for what it takes away, and it doesn't touch the EQ or your music.
- **Calibration window** (Width, at the bottom of the panel): each burst is a window that slides up and down the
  spectrum with its height (Slide): as wide as the whole range of heights (20 Hz to 20 kHz, or what's pinned) to
  start, evenly in the Heights spacing. The middle height is everything; lower, the window's top comes down and it's
  the low end, a sliver of the bottom at the very bottom; higher, its bottom goes up, a sliver of the top at the very
  top. The low cut and the high cut are one sound moving. (Three rows: up to 632 Hz, everything, and from 632 Hz
  up.) **Width** is the window as a share of the range, 5% to 200% (100% to start; double-click for it): narrower,
  the middle is a band round the middle and the ends are smaller slivers; wider, more of each end plays. With the
  Log spacing it's shown in octaves too. A window's level is made up for the octaves it leaves out.
- **Hold** (beside Play): plays every position at once, as steady noise with no envelope, until you stop it, rather
  than a burst at a time. Each position has its own noise, so they don't add up as one sound or cancel, and each is
  turned down by the square root of how many there are, so all of them together are about as loud as one. On a grid
  with positions selected, it holds just those. Speed, attack, release, depth and repeats do nothing while it's on.
  Not in Guided mode, which plays its arrangements in turn. In Line mode it's one noise moving along the line.
- **Other tops** (hidden for now: the code's still there, and a Top row comes back if its buttons are shown): **Cut**: each burst is its height as a low cut, up to the top (as it used to be). Width does nothing
  for either. **Tilt**: no cuts at all; the height tilts the slope instead. The middle height is the noise as it is
  (-4.5 dB an octave, the whole spectrum); lower, it falls faster with 20 Hz held where it was, so it's darker and
  quieter; higher, it falls slower (or rises) with 20 kHz held, so it's brighter and quieter. The slider under it
  (Tilt, +/-6 dB an octave to start, up to 12) is how far the lowest and highest heights tilt, on top of the noise's
  own slope; the tilt is a cascade of one shelf an octave. **Oct**: each burst
  is a band this many octaves wide (2 to start, 0.25 to 10), centred on its height, so the whole band moves with it.
  **Mel**: the band is this many mels wide (500 to start, 50 to 3800; 1000 mels is about 1 kHz), centred the same
  way: the same width to the ear wherever it is, so narrow in octaves up high and wide down low. The heights reach half a band past each end: at the very bottom, a band's top is the bottom
  frequency (20 Hz, or the one you've pinned), and at the very top its low cut is the top frequency, with every
  height between the same way along, in octaves or mels. So the low bursts are only their lowest frequencies, with
  no low cut and a top that comes down with the height, and the high bursts play right up to the top. (Spots on the
  graph get a band centred on their own frequency.) A band's level is made up for the octaves it
  leaves out, as a low cut's is. **Auto** (the grid's): its rows split the spectrum (20 Hz to 20 kHz, or what's
  pinned) into as many bands as there are rows, side by side with no overlap and nothing left out, evenly in the
  Heights spacing, and each row plays its own; the row labels are where each band starts. Elsewhere, Auto is as
  Cut. Grid row labels are the heights, not the bands' edges. None of it touches the EQ or your music.
- **Calibration pan** (the Pan button beside those; it's lit when either isn't the usual): two choices for the grid,
  Drag mode and the guided arrangements. **Spacing** is where positions across go: Even (the default), Centre
  (bunched towards the middle, where small differences are easiest to hear: halfway out becomes a quarter of the way
  out) or Sides (bunched out towards your ears). The ends and the middle stay put, and the dots are still drawn
  evenly. **Law** is how a position becomes a level in each ear: Power (the default: equal power, the middle 3 dB down
  in each ear), Linear (a straight crossfade: the middle is 6 dB down, and sounds quieter) or dB (every step across is
  the same number of dB between the ears, up to 30 dB at the ends, so hard left is still faintly in your right ear).
  On the graph, the law applies but the spacing doesn't: its pan range is your own.
- **Calibration noise**: two sliders at the bottom of the panel, both -4.5 dB an octave to start (double-click one
  for that again). **Slope** is how fast each burst falls away above its lowest frequency (pink noise falls 3).
  **Top line** is how fast the bursts' bottom edges fall from one burst to the next: each burst is turned up or down
  by its lowest frequency to put it on that line. With the two the same, as they start, every burst is that same
  noise cut off lower or higher, at the same level. Every burst has noise of its own (its own pink generator, or its own
  random place in the looped tilted noise), so bursts that overlap never add up as one sound, comb, or cancel.
- **Calibration on the graph** (the panel's "On graph" mode; the grid is the default): 3 spots (or 2 or 4),
  each playing from its frequency (a sharp low cut) up to 20 kHz. They show on the EQ graph as dashed
  lines with chips along the bottom: drag the lowest or highest spot to spread them out from (or in
  towards) the middle, which stays put, and a middle spot to move them all. Two spots have a grip
  between them to move both. They share a pan range (two thumbs); pan steps play each spot at that
  many positions across it, left to right, before the next spot plays. The one playing lights up.
  Zoom in on the graph to place them, and the bands, precisely.
- **Top bar**: undo/redo (Cmd+Z, Cmd+Shift+Z), the profile's preamp, auto gain (keeps
  loudness the same when you switch the EQ on and off), master volume (-30 to +24 dB, with the EQ
  on or off, with nothing limiting or compressing it: the whole signal path is linear, so a boost past full scale clips at your output), calibration, crossfeed, mono (left and right
  summed, the same in both ears, before the EQ and whether it's on or off; the calibration sounds stay where
  they are), and the EQ's on/off.

## Building

Needs CMake, the Command Line Tools, and JUCE 8.0.4 or newer at `~/JUCE`:

```
git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git ~/JUCE
./update.sh --no-pull
```

`update.sh` builds the VST3, runs the tests and a host check, installs it to
`~/Library/Audio/Plug-Ins/VST3`, keeps the previous version in `build/previous`, and restarts
CabinEQ System if it's running. Without `--no-pull` it pulls from GitHub first.

Tests on their own:

```
cmake --build build --target CabinEQ_Tests CabinEQ_HostCheck
build/CabinEQ_Tests_artefacts/Release/CabinEQ_Tests
build/CabinEQ_HostCheck_artefacts/Release/CabinEQ_HostCheck build/CabinEQ_artefacts/Release/VST3/CabinEQ.vst3
build/CabinEQ_Tests_artefacts/Release/CabinEQ_Tests --snapshot ui.png   # renders the UI
```

## How it fits together

- `CabinEqAudioProcessor`: the plugin. Profiles live in its parameters' ValueTree, which
  is the one source of truth; the processor listens to it and hands the selected profile
  to the audio path, so UI edits, undo and loading state all work the same way.
- `CabinEqProfile` / `CabinEqProfileManager`: read and edit profiles in that tree, and
  migrate state from older versions (a backup of the old state is saved to
  `~/Library/Application Support/CabinEQ/Backups` first).
- `PlaybackManager`: the audio path, which is `FilterChain` (a preallocated, smoothed pool of
  biquads), then `CurveFilter`, then `CrossfeedProcessor`, then gain, with a crossfaded bypass.
- `CurveResponse` / `CurveFilter`: curve mode. `CurveResponse` interpolates the points;
  `CurveFilter` designs a minimum-phase FIR from it (cepstral method, about 0.3 s long) on its own
  thread whenever the curve changes, and the audio thread swaps it into a zero-latency
  `juce::dsp::Convolution`, which crossfades from the old one. With no curve it's a no-op. Split
  ears get stereo filters with matched phase (`CurveFilter::designSplit`).
- `FilterDesign`: the biquad coefficients, shared by the audio and `BandEqCurve`, so the graph
  draws exactly what you hear.
- UI: `CabinEqPage` holds `ProfileList`, `CabinPeqGraph` and `BandInspector`, styled by
  `CabinEqLookAndFeel` and `Theme`.

## Making a release

```
./package.sh
```

This makes `dist/CabinEQ-System-<version>.dmg`, which is ready to share: CabinEQ System, with CabinEQ built into it,
for Apple silicon and Intel, on macOS 14.2 or later. It builds and tests everything, and signs the plugin and
app with the Developer ID certificate and the hardened runtime (`packaging/CabinEQSystem.entitlements`). It
notarizes and staples the app and the disk image, and checks them the way Gatekeeper will on a Mac that's never
seen them. The disk image opens to a window with an arrow to drag the app into Applications.

The first time, save your App Store Connect login for notarizing (it needs an app-specific password from
account.apple.com):

```
xcrun notarytool store-credentials "CabinEQ" --apple-id <your Apple ID> --team-id E88BK26E9L
```

It also needs `dmgbuild` (`python3 -m pip install --user dmgbuild`). `./package.sh --no-notarize` does
everything but notarizing. The version comes from `SystemAudioTap/CMakeLists.txt`.

Opened from Applications, the app uses the CabinEQ inside it; its setup checklist offers to install that for
DAWs too. A development build (from `update.sh`) uses the one in `~/Library/Audio/Plug-Ins/VST3`.
