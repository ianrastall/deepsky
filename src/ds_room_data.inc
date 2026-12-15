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
    {STROKE,NIGHT,NIGHT,0,-36,0,-29},
    {BLOCK|PAIR,BRASS,INK,36,-14,7,12},
    {ROUND|PAIR,GLOW,INK,39,-9,2,2},
    {STROKE|PAIR,MID,MID,13,-25,21,-25,0,0,0,0,3,0,6}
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
    {STUDS,BRASS,INK,0,-88,11,1,10},
    {STROKE,INK,INK,10,-117,10,-106,0,0,0,0,5,4,-2},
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
    {ROUND,BRASS,INK,0,-139,11,2,0,0,0,0,4,0,5},
    {ROUND,GLOW,MID,-31,-87,2,2,0,0,0,0,3,31,0},
    {BLOCK,BRASS,INK,-48,-70,96,3},
    {STROKE|PAIR,INK,INK,36,-59,15,-34},
    {BLOCK|PAIR,BRASS,INK,29,-9,16,7}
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

/* Radial records use center, inner/outer radius, count, rotation in degrees,
 * then petal half-width. STUDS uses orbit and dot radius. GEAR uses radius
 * and tooth count. Like other marks these can be paired and repeated. */
static const Mark song_cage[] = {
    {PANEL|PAIR,SHADE,INK,20,-32,30,-32,41,-3,34,-3},
    {BLOCK,RUST,EDGE,-41,-39,82,12},
    {ROUND,BRASS,INK,0,-38,41,7},
    {ROUND,BRASS,INK,0,-145,8,9},
    {ROUND,STONE,INK,0,-145,4,5},
    {ROUND,SEA,INK,0,-104,37,34},
    {BLOCK,SEA,INK,-37,-104,74,65},
    {STROKE,INK,INK,-36,-67,36,-67},
    {PANEL,JADE,INK,6,-73,-30,-58,-14,-80,1,-86},
    {ROUND,BRASS,INK,1,-78,14,10},
    {ROUND,GLOW,INK,11,-89,9,10},
    {ROUND,NIGHT,NIGHT,14,-91,2,2},
    {PANEL,RUST,INK,18,-90,27,-87,18,-84,18,-87},
    {STROKE,INK,INK,-30,-104,-30,-39,0,0,0,0,6,12,0},
    {STROKE|PAIR,INK,INK,0,-135,30,-104},
    {STROKE|PAIR,INK,INK,0,-135,14,-104},
    {BLOCK,BRASS,INK,-39,-106,78,5,0,0,0,0,2,0,56},
    {ROUND,BRASS,EDGE,0,-136,10,5},
    {ROUND,GLOW,INK,-32,-33,2,2,0,0,0,0,9,8,0}
};

static const Mark gramophone[] = {
    {BLOCK|PAIR,BRASS,INK,29,-9,12,7},
    {BLOCK,RUST,EDGE,-42,-54,84,46},
    {BLOCK,STONE,INK,-35,-47,70,31},
    {STROKE,FAINT,FAINT,-29,-43,-29,-19,0,0,0,0,10,6,0},
    {ROUND,BRASS,INK,0,-31,13,13},
    {PETALS,RUST,INK,0,-31,1,11,6,0,3},
    {BLOCK,BRASS,INK,-46,-57,92,6},
    {ROUND,NIGHT,INK,-4,-58,35,6},
    {ROUND,BRASS,MID,-4,-59,11,3},
    {STROKE,INK,INK,39,-35,54,-35},
    {STROKE,INK,INK,54,-35,54,-21},
    {ROUND,BRASS,INK,56,-21,6,3},
    {BLOCK,BRASS,EDGE,-41,-99,9,41},
    {PANEL,BRASS,INK,-41,-99,-29,-117,22,-129,7,-103},
    {PANEL,BRASS,EDGE,-28,-106,13,-157,40,-88,0,-93},
    {ROUND,BRASS,EDGE,23,-122,36,39},
    {ROUND,RUST,INK,23,-122,32,35},
    {SPOKES,GLOW,GLOW,23,-122,8,32,14},
    {ROUND,NIGHT,INK,23,-122,10,11},
    {STUDS,BRASS,INK,23,-122,14,1,14}
};

static const Mark diving_helm[] = {
    {BLOCK,SHADE,INK,-44,-16,88,14},
    {BLOCK,RUST,EDGE,-37,-66,74,50},
    {BLOCK|PAIR,BRASS,INK,24,-64,7,48},
    {BLOCK,NIGHT,INK,-17,-50,34,19},
    {STROKE,BRASS,BRASS,-12,-45,12,-45,0,0,0,0,3,0,5},
    {ROUND,BRASS,EDGE,0,-66,51,12},
    {BLOCK,BRASS,INK,-33,-93,66,26},
    {ROUND,BRASS,EDGE,0,-113,41,40},
    {BLOCK|PAIR,RUST,EDGE,35,-125,11,26},
    {BLOCK|PAIR,GLOW,INK,41,-121,8,18},
    {ROUND,RUST,INK,0,-110,32,32},
    {STUDS,GLOW,INK,0,-110,28,2,16},
    {ROUND,NIGHT,INK,0,-110,24,24},
    {ROUND,FOAM,FOAM,-8,-119,7,4},
    {STROKE,BRASS,BRASS,-15,-127,-15,-93,0,0,0,0,4,10,0},
    {STROKE,BRASS,BRASS,-19,-121,19,-121,0,0,0,0,3,0,11},
    {ROUND|PAIR,RUST,INK,24,-75,8,7},
    {ROUND|PAIR,STAR,INK,24,-75,3,3},
    {BLOCK,BRASS,EDGE,-10,-157,20,7}
};

static const Mark spinning_wheel[] = {
    {PANEL|PAIR,STONE,EDGE,25,-40,34,-40,46,-3,38,-3},
    {BLOCK,RUST,INK,-48,-46,96,9},
    {BLOCK,RUST,EDGE,-26,-98,9,56},
    {ROUND,RUST,EDGE,-20,-91,44,44},
    {ROUND,STONE,INK,-20,-91,38,38},
    {SPOKES,RUST,INK,-20,-91,6,38,16},
    {STUDS,BRASS,INK,-20,-91,32,2,16},
    {ROUND,BRASS,INK,-20,-91,10,10},
    {ROUND,RUST,INK,-20,-91,5,5},
    {BLOCK,RUST,INK,37,-136,7,90},
    {BLOCK,BRASS,INK,28,-117,26,5,0,0,0,0,2,0,28},
    {ROUND,GLOW,INK,41,-110,11,4,0,0,0,0,5,0,5},
    {STROKE,INK,INK,-21,-135,42,-117},
    {STROKE,INK,INK,-7,-49,39,-84},
    {PANEL,RUST,INK,-21,-17,22,-11,22,-5,-21,-10},
    {STROKE,INK,INK,-21,-91,-21,-16}
};

static const Mark tide_gauge[] = {
    {BLOCK,SHADE,INK,-35,-14,70,13},
    {BLOCK,RUST,INK,-25,-119,50,104},
    {BLOCK,NIGHT,INK,-19,-91,38,72},
    {BLOCK,SEA,FOAM,-12,-86,24,62},
    {STROKE,STAR,STAR,-12,-80,-3,-80,0,0,0,0,9,0,6},
    {BLOCK,BRASS,INK,-18,-55,36,5},
    {ROUND,GLOW,INK,0,-52,6,6},
    {BLOCK|PAIR,BRASS,INK,28,-107,5,92},
    {ROUND,BRASS,EDGE,0,-119,35,35},
    {ROUND,PAPER,INK,0,-119,29,29},
    {SPOKES,INK,INK,0,-119,22,28,24},
    {PANEL,RUST,INK,-3,-118,15,-138,3,-116,-8,-111},
    {ROUND,BRASS,INK,0,-119,5,5},
    {STUDS,RUST,INK,0,-119,32,1,12}
};

static const Mark shrine[] = {
    {BLOCK,STONE,EDGE,-47,-10,94,9},
    {BLOCK,SHADE,INK,-37,-23,74,13},
    {BLOCK,NIGHT,INK,-32,-104,64,81},
    {BLOCK|PAIR,BRASS,EDGE,28,-106,7,85},
    {BLOCK|PAIR,RUST,INK,25,-102,13,9,0,0,0,0,2,0,67},
    {ROUND,BRASS,INK,0,-64,22,22},
    {PETALS,RUST,INK,0,-64,2,21,8,0,4},
    {ROUND,GLOW,INK,0,-64,7,7},
    {PANEL|PAIR,RUST,EDGE,0,-127,32,-112,52,-107,0,-102},
    {PANEL|PAIR,BRASS,INK,0,-143,25,-131,38,-128,0,-123},
    {ROUND,BRASS,INK,0,-147,6,8},
    {STROKE|PAIR,INK,INK,45,-105,45,-83},
    {ROUND|PAIR,BRASS,INK,45,-82,5,5},
    {STROKE,BRASS,BRASS,-30,-19,30,-19,0,0,0,0,2,0,5}
};

static const Mark ship_model[] = {
    {PANEL|PAIR,SHADE,INK,24,-44,31,-44,39,-2,30,-2},
    {BLOCK,RUST,EDGE,-52,-49,104,9},
    {BLOCK,BRASS,INK,-4,-147,6,85},
    {BLOCK,RUST,INK,31,-121,4,57},
    {PANEL,RUST,INK,-1,-146,23,-141,17,-138,-1,-135},
    {STROKE,INK,INK,-58,-80,-3,-145},
    {STROKE,INK,INK,0,-143,56,-79},
    {PANEL,STAR,MID,-8,-130,-10,-102,-42,-97,-23,-121},
    {PANEL,STONE,INK,-10,-99,-8,-76,-51,-77,-42,-94},
    {PANEL,SEA,INK,5,-128,28,-110,28,-80,7,-78},
    {PANEL,STAR,MID,38,-107,55,-82,46,-80,38,-80},
    {STROKE,INK,INK,-37,-73,-32,-100,0,0,0,0,3,7,0},
    {PANEL,RUST,EDGE,-60,-79,58,-73,32,-51,-31,-51},
    {BLOCK,BRASS,INK,-43,-73,87,5},
    {ROUND,NIGHT,GLOW,-31,-61,3,3,0,0,0,0,7,10,0},
    {STROKE,BRASS,BRASS,-57,-77,-66,-89}
};

static const Mark compressor[] = {
    {BLOCK,SHADE,EDGE,-51,-15,102,13},
    {BLOCK|PAIR,BRASS,INK,23,-119,19,104},
    {ROUND|PAIR,BRASS,INK,32,-118,10,8},
    {BLOCK|PAIR,RUST,INK,20,-100,25,7,0,0,0,0,3,0,31},
    {BLOCK,RUST,EDGE,-37,-122,74,10},
    {ROUND,BRASS,EDGE,0,-125,24,24},
    {ROUND,STONE,INK,0,-125,19,19},
    {SPOKES,INK,INK,0,-125,14,18,16},
    {STROKE,RUST,RUST,0,-125,-9,-136},
    {BLOCK,NIGHT,INK,-26,-85,52,67},
    {GEAR,BRASS,INK,-7,-65,18,0,12},
    {GEAR,BRASS,INK,9,-35,15,0,10,15},
    {ROUND|PAIR,GLOW,INK,32,-96,2,2,0,0,0,0,3,0,31}
};

static const Mark loom[] = {
    {BLOCK|PAIR,RUST,EDGE,37,-142,8,139},
    {BLOCK|PAIR,SHADE,INK,31,-9,20,7},
    {BLOCK,BRASS,INK,-50,-132,100,10,0,0,0,0,2,0,96},
    {STROKE,INK,INK,-31,-121,-31,-35,0,0,0,0,16,4,0},
    {BLOCK,JADE,INK,-31,-95,62,65},
    {BLOCK,BRASS,INK,-32,-91,64,5,0,0,0,0,2,0,50},
    {PANEL,SEA,INK,-28,-62,0,-85,28,-62,0,-40},
    {PANEL,RUST,INK,-19,-62,0,-78,19,-62,0,-47},
    {ROUND,GLOW,INK,0,-62,7,7},
    {STROKE,JADE,JADE,-30,-26,-30,-15,0,0,0,0,13,5,0},
    {BLOCK,RUST,INK,-48,-115,96,6},
    {ROUND|PAIR,BRASS,INK,41,-139,6,6}
};

static const Mark seed_cart[] = {
    {BLOCK,STONE,INK,-41,-85,81,52},
    {BLOCK,RUST,INK,-47,-90,94,9,0,0,0,0,2,0,49},
    {STROKE,MID,MID,-34,-81,-34,-42,0,0,0,0,8,10,0},
    {PANEL|PAIR,JADE,INK,4,-90,14,-128,36,-135,18,-89},
    {PANEL|PAIR,JADE,INK,22,-90,40,-111,54,-111,32,-89},
    {STROKE,INK,INK,0,-91,0,-138},
    {PETALS,BRASS,INK,0,-132,5,22,10,0,5},
    {ROUND,RUST,INK,0,-132,9,9},
    {ROUND|PAIR,RUST,EDGE,26,-24,22,22},
    {ROUND|PAIR,STONE,INK,26,-24,17,17},
    {SPOKES|PAIR,INK,INK,26,-24,2,17,10},
    {ROUND|PAIR,BRASS,INK,26,-24,5,5},
    {BLOCK,BRASS,INK,-16,-73,32,17},
    {STROKE,INK,INK,-10,-67,10,-67,0,0,0,0,2,0,5}
};

static const Mark astrolabe[] = {
    {BLOCK,SHADE,EDGE,-39,-11,78,10},
    {PANEL|PAIR,BRASS,INK,3,-73,11,-73,29,-11,20,-11},
    {ROUND,BRASS,EDGE,0,-98,55,55},
    {ROUND,NIGHT,INK,0,-98,49,49},
    {SPOKES,GLOW,GLOW,0,-98,42,49,36},
    {ROUND,SEA,BRASS,0,-98,38,38},
    {PETALS,FOAM,INK,0,-98,2,37,12,0,5},
    {PETALS,STAR,INK,0,-98,0,30,4,0,6},
    {PANEL,BRASS,INK,-46,-66,-50,-72,46,-130,50,-124},
    {ROUND,RUST,INK,0,-98,9,9},
    {ROUND,GLOW,INK,0,-98,4,4},
    {ROUND,BRASS,EDGE,48,-127,5,5},
    {ROUND,BRASS,EDGE,-48,-69,5,5}
};

/* Full wall elevations. Baseline is the same as a freestanding prop. */
static const Mark rose_window[] = {
    {BLOCK,STONE,EDGE,-149,-39,298,21},
    {BLOCK|PAIR,SHADE,INK,116,-245,16,205},
    {BLOCK|PAIR,BRASS,INK,112,-230,24,11,0,0,0,0,3,0,83},
    {ROUND,BRASS,EDGE,0,-151,126,126},
    {ROUND,NIGHT,INK,0,-151,120,120},
    {STUDS,STAR,INK,0,-151,114,3,48},
    {PETALS,SEA,BRASS,0,-151,48,109,16,0,15},
    {PETALS,JADE,INK,0,-151,58,103,16,0,9},
    {PETALS,RUST,BRASS,0,-151,24,80,16,11,9},
    {STUDS,GLOW,INK,0,-151,84,4,16},
    {ROUND,BRASS,INK,0,-151,51,51},
    {ROUND,NIGHT,INK,0,-151,46,46},
    {PETALS,STAR,INK,0,-151,4,45,12,0,6},
    {ROUND,GLOW,INK,0,-151,16,16},
    {SPOKES,RUST,RUST,0,-151,7,14,12},
    {ROUND,RUST,EDGE,0,-151,6,6}
};

static const Mark orrery_wall[] = {
    {BLOCK,SHADE,EDGE,-186,-253,372,217},
    {BLOCK,NIGHT,BRASS,-179,-245,358,200},
    {STROKE,FOAM,FOAM,-162,-225,-162,-63,0,0,0,0,13,27,0},
    {STROKE,FOAM,FOAM,-162,-225,162,-225,0,0,0,0,7,0,27},
    {ROUND,NIGHT,BRASS,0,-144,95,95},
    {SPOKES,GLOW,GLOW,0,-144,85,93,48},
    {ROUND,NIGHT,FOAM,0,-144,76,76},
    {ROUND,NIGHT,FOAM,0,-144,58,58},
    {ROUND,NIGHT,FOAM,0,-144,39,39},
    {PETALS,BRASS,BRASS,0,-144,14,33,16,0,3},
    {ROUND,GLOW,RUST,0,-144,19,19},
    {ROUND,SEA,BRASS,27,-172,6,6},
    {ROUND,RUST,GLOW,-54,-164,10,10},
    {ROUND,JADE,STAR,58,-95,12,12},
    {STROKE,GLOW,GLOW,38,-89,78,-101},
    {ROUND|PAIR,STONE,INK,133,-196,23,23},
    {ROUND|PAIR,NIGHT,BRASS,139,-201,19,19},
    {PETALS|PAIR,GLOW,INK,133,-91,3,31,8,0,5},
    {ROUND|PAIR,BRASS,INK,133,-91,7,7},
    {STUDS,STAR,INK,0,-144,81,2,24},
    {BLOCK,BRASS,INK,-152,-40,304,9},
    {PANEL|PAIR,RUST,INK,105,-30,141,-30,141,0,121,0}
};

static const Mark counting_house[] = {
    {BLOCK,RUST,EDGE,-171,-227,342,220},
    {BLOCK,NIGHT,INK,-160,-217,320,194},
    {BLOCK|PAIR,BRASS,INK,150,-216,10,194},
    {BLOCK|PAIR,STONE,INK,57,-211,86,27,0,0,0,0,6,0,31},
    {BLOCK|PAIR,SHADE,MID,65,-205,70,15,0,0,0,0,6,0,31},
    {BLOCK|PAIR,BRASS,INK,83,-201,34,9,0,0,0,0,6,0,31},
    {ROUND|PAIR,INK,INK,100,-196,3,3,0,0,0,0,6,0,31},
    {BLOCK,BRASS,INK,-50,-207,100,176},
    {BLOCK,NIGHT,EDGE,-44,-201,88,164},
    {GEAR,BRASS,INK,-9,-161,34,0,18},
    {GEAR,BRASS,INK,20,-118,19,0,11,13},
    {GEAR,BRASS,INK,-15,-88,28,0,14,7},
    {GEAR,BRASS,INK,22,-61,19,0,11},
    {BLOCK,BRASS,INK,-180,-237,360,13},
    {PANEL,RUST,INK,-149,-237,-62,-262,62,-262,149,-237},
    {ROUND,BRASS,EDGE,0,-250,25,25},
    {PETALS,RUST,INK,0,-250,4,22,8,0,6},
    {ROUND,GLOW,INK,0,-250,6,6},
    {BLOCK,BRASS,INK,-178,-14,356,13}
};

static const Prop wall_pieces[] = {SHAPE(rose_window), SHAPE(orrery_wall), SHAPE(counting_house)};


/* The order of the entries gives each prop its ID. Dynamic objects retain
 * their drawing functions, including the fern used inside the conservatory. */
static const Prop props[] = {
    {.draw=fern}, SHAPE(chest), SHAPE(scope), SHAPE(crystal_bed), SHAPE(still),
    {.draw=candlestand}, {.draw=specimen}, {.draw=urn},
    SHAPE(sandglass), SHAPE(harp), SHAPE(balance),
    SHAPE(song_cage), SHAPE(gramophone), SHAPE(diving_helm), SHAPE(spinning_wheel),
    SHAPE(tide_gauge), SHAPE(shrine), SHAPE(ship_model), SHAPE(compressor),
    SHAPE(loom), SHAPE(seed_cart), SHAPE(astrolabe)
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
    {0, 0, 4, { 6, 3, 7, 5}, {10, 0}},
    {2, 2, 6, {16,11, 9, 5}, {19,20}},
    {1, 0, 7, {17,21, 2,13}, {15, 8}},
    {0, 1, 8, {10,14,18, 1}, {12,15}},
    {2, 1, 2, {11,20, 0,16}, { 7,14}},
    {1, 2, 1, {12,15,18,21}, {14, 4}},
    {0, 0, 4, {13,17, 6,15}, { 1,21}},
    {2, 1, 3, { 9,12,19,11}, {16, 5}},
    {0, 2, 0, {14,10,20,19}, {11,17}},
    {1, 0, 7, {21,17, 8,15}, { 2,13}},
    {0, 2, 8, {18,13,15,12}, { 4, 6}},
    {2, 1, 6, {19,16, 3,11}, {20, 0}},
    {1, 2, 5, {20, 7,12,14}, {18, 9}}
};
