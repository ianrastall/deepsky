/* Static vector shapes, compiled into the executable. Units relative to the
 * center of the base. For mirror pairs draw the positive half first.
 *    shape, fill, outline, x, y, w, h     (rectangles and ellipses)
 *    shape, color, color, x1, y1, x2, y2 (lines)
 *    shape, fill, outline, x1, y1, ... x4, y4 (panels)
 * Optional repeat and offset fields follow the eight coordinate values. */
static const Mark chest[] = {
    {BLOCK,RUST,EDGE,-43,-44,86,42},
    {STROKE,INK,INK,-43,-35,43,-35,0,0,0,0,4,0,8},
    {BLOCK|PAIR,SHADE,INK,25,-49,17,6},
    {BLOCK|PAIR,SHADE,INK,8,-58,17,15},
    {BLOCK,SHADE,INK,-8,-61,16,18},
    {BLOCK|PAIR,BRASS,INK,26,-58,8,56},
    {ROUND|PAIR,INK,INK,30,-10,1,1,0,0,0,0,4,0,-13},
    {BLOCK,BRASS,INK,-44,-44,88,6},
    {BLOCK,BRASS,EDGE,-9,-45,18,21},
    {ROUND,NIGHT,INK,0,-36,4,4},
    {STROKE,NIGHT,NIGHT,0,-36,0,-29}
};

static const Mark scope[] = {
    {PANEL|PAIR,SHADE,INK,45,-3,39,-3,-5,-89,3,-89},
    {PANEL,SHADE,INK,0,-3,-6,-3,-5,-89,3,-89},
    {BLOCK,BRASS,INK,-51,-7,13,6,0,0,0,0,3,42,0},
    {ROUND,BRASS,EDGE,0,-88,15,15},
    {ROUND,STONE,INK,0,-88,8,8},
    {PANEL,STONE,EDGE,-62,-80,-29,-96,-29,-88,-62,-72},
    {PANEL,BRASS,EDGE,-31,-98,2,-114,2,-100,-31,-84},
    {PANEL,STONE,EDGE,0,-116,33,-132,33,-112,0,-96},
    {PANEL,BRASS,EDGE,31,-134,64,-150,64,-124,31,-108},
    {STROKE,GLOW,GLOW,-27,-97,62,-146},
    {ROUND,BRASS,INK,33,-121,4,13},
    {ROUND,BRASS,INK,64,-137,6,18},
    {ROUND,NIGHT,INK,67,-137,6,17},
    {ROUND,SEA,FOAM,69,-140,2,8}
};

static const Mark crystal_bed[] = {
    {PANEL|PAIR,SEA,INK,18,-12,40,-49,50,-74,28,-12},
    {PANEL|PAIR,JADE,INK,28,-12,50,-74,60,-54,38,-12},
    {PANEL|PAIR,SEA,INK,4,-12,15,-90,25,-115,14,-12},
    {PANEL|PAIR,JADE,INK,14,-12,25,-115,35,-95,24,-12},
    {PANEL,SEA,INK,-10,-12,-10,-117,0,-142,0,-12},
    {PANEL,JADE,INK,0,-12,0,-142,10,-122,10,-12},
    {STROKE,GLOW,GLOW,-6,-116,-5,-24},
    {STROKE|PAIR,FOAM,FOAM,26,-113,34,-95},
    {STROKE|PAIR,GLOW,GLOW,44,-50,23,-24},
    {BLOCK,STONE,INK,-45,-20,90,18},
    {BLOCK,BRASS,INK,-49,-22,98,6},
    {ROUND,RUST,INK,-36,-10,2,2,0,0,0,0,7,12,0}
};

static const Mark still[] = {
    {BLOCK|PAIR,SHADE,INK,33,-69,8,68},
    {BLOCK,RUST,EDGE,-53,-73,106,9},
    {BLOCK|PAIR,STONE,INK,26,-108,10,23},
    {BLOCK,STONE,INK,-5,-122,10,37},
    {ROUND,STONE,INK,-31,-89,15,15,0,0,0,0,3,31,0},
    {ROUND,RUST,INK,-31,-85,12,9},
    {ROUND,JADE,INK,0,-85,12,9},
    {ROUND,BRASS,INK,31,-85,12,9},
    {BLOCK|PAIR,BRASS,INK,24,-112,14,5},
    {BLOCK,BRASS,INK,-7,-126,14,5},
    {STROKE,PAPER,PAPER,-39,-96,-41,-91,0,0,0,0,3,31,0},
    {STROKE|PAIR,INK,INK,31,-112,31,-131},
    {STROKE|PAIR,INK,INK,31,-131,0,-145},
    {STROKE,INK,INK,0,-126,0,-145},
    {ROUND,BRASS,INK,0,-139,11,2,0,0,0,0,4,0,5}
};

static const Mark sandglass[] = {
    {BLOCK|PAIR,BRASS,EDGE,32,-141,6,135},
    {ROUND|PAIR,RUST,INK,35,-73,6,6},
    {PANEL,SEA,INK,-27,-129,27,-129,4,-75,-4,-75},
    {PANEL,SEA,INK,-4,-74,4,-74,27,-19,-27,-19},
    {PANEL,BRASS,BRASS,-18,-112,18,-112,2,-75,-2,-75},
    {PANEL,BRASS,BRASS,-19,-23,-2,-41,2,-41,19,-23},
    {STROKE,GLOW,GLOW,0,-86,0,-35},
    {STROKE,FOAM,FOAM,-23,-125,-6,-82},
    {STROKE,FOAM,FOAM,-6,-67,-22,-24},
    {BLOCK,SHADE,INK,-43,-140,86,10,0,0,0,0,2,0,120},
    {ROUND,BRASS,EDGE,0,-141,44,5},
    {ROUND,BRASS,EDGE,0,-8,44,5},
    {ROUND|PAIR,BRASS,INK,35,-150,5,6}
};

static const Mark harp[] = {
    {PANEL,RUST,EDGE,-41,-139,-26,-145,35,-39,29,-13},
    {STROKE,BRASS,BRASS,-38,-133,27,-24},
    {STROKE,BRASS,BRASS,-22,-132,-22,-123},
    {STROKE,BRASS,BRASS,-15,-129,-15,-111},
    {STROKE,BRASS,BRASS,-8,-125,-8,-99},
    {STROKE,BRASS,BRASS,-1,-124,-1,-87},
    {STROKE,BRASS,BRASS,6,-126,6,-75},
    {STROKE,BRASS,BRASS,13,-129,13,-63},
    {STROKE,BRASS,BRASS,20,-133,20,-51},
    {PANEL,BRASS,INK,-35,-141,0,-129,0,-119,-37,-130},
    {PANEL,BRASS,INK,0,-129,35,-151,35,-138,0,-119},
    {BLOCK,BRASS,INK,28,-145,10,132},
    {ROUND,STONE,INK,33,-148,11,11},
    {ROUND,JADE,INK,33,-148,6,6},
    {BLOCK,RUST,INK,23,-128,20,7,0,0,0,0,2,0,99},
    {PANEL,SHADE,INK,-8,-3,14,-18,40,-18,49,-3}
};

static const Mark balance[] = {
    {BLOCK,SHADE,INK,-36,-13,72,12},
    {BLOCK,BRASS,EDGE,-5,-133,10,120},
    {ROUND,BRASS,INK,0,-24,12,12},
    {STROKE|PAIR,INK,INK,40,-114,19,-60},
    {STROKE|PAIR,INK,INK,40,-114,61,-60},
    {STROKE|PAIR,INK,INK,40,-114,40,-60},
    {PANEL|PAIR,BRASS,INK,17,-60,63,-60,49,-46,31,-46},
    {ROUND|PAIR,STONE,INK,40,-60,23,4},
    {BLOCK,BRASS,EDGE,-43,-120,86,7},
    {ROUND,BRASS,EDGE,0,-117,14,14},
    {ROUND,STONE,INK,0,-117,10,10},
    {STROKE,RUST,RUST,0,-117,5,-124},
    {PANEL,RUST,INK,-7,-141,0,-155,7,-141,0,-131}
};

/* The order of the entries gives each prop its ID. Dynamic objects retain
 * their drawing functions, including the fern used inside the conservatory. */
static const Prop props[] = {
    {.draw=fern}, SHAPE(chest), SHAPE(scope), SHAPE(crystal_bed), SHAPE(still),
    {.draw=candlestand}, {.draw=specimen}, {.draw=urn},
    SHAPE(sandglass), SHAPE(harp), SHAPE(balance)
};

/* Each row supplies one way to furnish a room. Rotate through its four
 * corner IDs by compass bearing, then pick the back pair by free wall.
 *   light, screen, focal wall, corners,          rear pair */
static const RoomStyle styles[] = {
    {1, 0, 5, { 2, 9, 1, 7}, { 0, 8}},
    {2, 2, 0, { 5, 6, 7, 8}, { 1,10}},
    {0, 1, 1, { 2, 1, 5,10}, { 0, 3}},
    {1, 1, 2, { 4, 0, 6, 3}, { 7, 1}},
    {2, 0, 3, { 9, 2,10, 7}, { 1, 4}},
    {0, 2, 4, { 3, 7, 5, 2}, { 4, 6}},
    {1, 0, 5, { 8,10, 5, 1}, { 2, 9}},
    {2, 2, 0, { 9, 0, 4, 3}, { 8, 2}},
    {0, 1, 1, { 2, 5,10, 6}, { 4, 1}},
    {1, 2, 2, { 7, 8, 0, 6}, { 5, 9}},
    {2, 1, 3, { 0, 9, 4, 2}, { 3, 8}},
    {0, 0, 4, { 6, 3, 7, 5}, {10, 0}}
};
