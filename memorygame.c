#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Game configuration constants */
#define MAX_ITEMS 100
#define MAX_LEN 64
#define NAME_LEN 32
#define LABEL_LEN 48
#define MAX_LEADERBOARD 10
#define LEADERBOARD_FILE "scores.txt"

#define SCORE_PER_STAGE 10
#define SPEED_BONUS 5
#define STREAK_INTERVAL 5
#define STREAK_BONUS 25
#define HINT_COST 5
#define TYPO_MAX_DIST 2
#define NUM_CATEGORIES 11
#define NUM_DIFFICULTIES 3
#define NUM_MODES 5

typedef enum {
    MODE_CLASSIC = 0,
    MODE_REVERSE,
    MODE_RANDOM_START,
    MODE_MIXED_SURVIVAL,
    MODE_TWO_PLAYER
} GameMode;

typedef enum {
    MISTAKE_NONE = 0,
    MISTAKE_SEQUENCE,
    MISTAKE_FORMAT,
    MISTAKE_DUPLICATE,
    MISTAKE_CATEGORY,
    MISTAKE_UNKNOWN_WORD,
    MISTAKE_TIMEOUT
} MistakeType;

typedef struct {
    const char *name;
    const char *desc;
    int lives;
    int timeLimitSec;   /* 0 = no time limit */
    int speedTargetSec; /* bonus awarded if stage completed within this time */
} DifficultyConfig;

typedef struct {
    const char *name;
    const char *desc;
} ModeConfig;

typedef struct {
    const char *name;
    const char *examples;
    const char *filename;
    const char *const *fallbackWords;
    int fallbackCount;
    char **words;
    int wordCount;
    int wordCap;
    int loadedFromFile;
} Category;

typedef struct {
    char name[NAME_LEN];
    char label[LABEL_LEN];
    int stage;
    int score;
} LeaderboardEntry;

typedef struct {
    int gamesPlayed;
    int totalStagesCleared;
    int totalRecallsAttempted;
    int totalRecallsCorrect;
    int bestScore;
} SessionStats;

static const DifficultyConfig DIFFICULTIES[NUM_DIFFICULTIES] = {
    {"Easy",   "3 lives, no time limit",                      3,  0,  0},
    {"Medium", "2 lives, 15s/stage (+5 speed bonus <= 7s)",   2, 15,  7},
    {"Hard",   "1 life (Sudden Death), 10s/stage (+5 <= 5s)", 1, 10,  5}
};

static const ModeConfig MODES[NUM_MODES] = {
    {"Classic",        "Recall all previous words in forward order"},
    {"Reverse Recall", "Recall all previous words in REVERSE order"},
    {"Random Start",   "Computer gives the 1st random word to start"},
    {"Mixed Survival", "Category switches every 5 stages"},
    {"Two-Player",     "Pass-and-play: take turns until someone fails"}
};

/* Built-in fallback word lists (used if external words/*.txt file is missing). */
static const char *const FRUIT_FALLBACK[] = {
    "apple", "banana", "orange", "mango", "grape", "grapes", "pineapple",
    "strawberry", "watermelon", "papaya", "guava", "kiwi", "pear", "peach",
    "plum", "cherry", "blueberry", "blackberry", "raspberry", "cranberry",
    "pomegranate", "lychee", "litchi", "fig", "date", "dates", "coconut",
    "avocado", "apricot", "nectarine", "melon", "cantaloupe", "honeydew",
    "lemon", "lime", "grapefruit", "mandarin", "tangerine", "clementine",
    "pomelo", "dragonfruit", "passionfruit", "jackfruit", "durian",
    "starfruit", "persimmon", "quince", "mulberry", "gooseberry",
    "sapodilla", "chikoo", "rambutan", "tamarind", "elderberry", "olive"
};

static const char *const VEGETABLE_FALLBACK[] = {
    "tomato", "potato", "carrot", "onion", "garlic", "ginger", "spinach",
    "broccoli", "cauliflower", "cabbage", "lettuce", "cucumber", "pumpkin",
    "eggplant", "brinjal", "aubergine", "zucchini", "radish", "turnip",
    "beetroot", "beet", "pea", "peas", "bean", "beans", "corn", "maize",
    "pepper", "capsicum", "chili", "chilli", "celery", "leek", "asparagus",
    "artichoke", "mushroom", "okra", "ladyfinger", "bhindi", "gourd",
    "squash", "yam", "sweetpotato", "kale", "arugula", "chard", "bokchoy",
    "fennel", "parsnip", "rutabaga", "shallot", "scallion", "chives",
    "watercress", "horseradish", "cassava", "taro", "parsley", "coriander",
    "mint", "fenugreek", "drumstick"
};

static const char *const VEHICLE_FALLBACK[] = {
    "car", "bus", "truck", "van", "bike", "bicycle", "motorcycle",
    "motorbike", "scooter", "moped", "train", "tram", "subway", "metro",
    "monorail", "airplane", "aeroplane", "plane", "jet", "helicopter",
    "chopper", "glider", "rocket", "spacecraft", "spaceship", "boat", "ship",
    "yacht", "ferry", "submarine", "canoe", "kayak", "raft", "sailboat",
    "speedboat", "hovercraft", "tractor", "bulldozer", "excavator", "crane",
    "ambulance", "firetruck", "taxi", "cab", "limousine", "jeep", "sedan",
    "hatchback", "coupe", "convertible", "wagon", "minivan", "trailer",
    "rickshaw", "autorickshaw", "forklift", "snowmobile", "skateboard",
    "segway", "cycle", "lorry", "trolley", "tank", "barge"
};

static const char *const COLOR_FALLBACK[] = {
    "red", "blue", "green", "yellow", "orange", "purple", "violet",
    "indigo", "pink", "black", "white", "gray", "grey", "brown", "cyan",
    "magenta", "maroon", "navy", "teal", "turquoise", "aqua", "beige",
    "cream", "tan", "khaki", "olive", "lime", "mint", "coral", "salmon",
    "peach", "gold", "golden", "silver", "bronze", "copper", "platinum",
    "crimson", "scarlet", "ruby", "emerald", "sapphire", "amber", "ivory",
    "charcoal", "lavender", "lilac", "plum", "ochre", "burgundy", "mustard",
    "saffron", "rust", "rose", "pearl", "ebony", "jade", "mauve", "azure"
};

static const char *const AQUATIC_FALLBACK[] = {
    "shark", "dolphin", "whale", "octopus", "squid", "jellyfish",
    "starfish", "seahorse", "crab", "lobster", "shrimp", "prawn", "oyster",
    "clam", "mussel", "turtle", "tortoise", "seal", "walrus", "manatee",
    "dugong", "otter", "penguin", "salmon", "tuna", "trout", "cod",
    "sardine", "mackerel", "goldfish", "catfish", "clownfish", "angelfish",
    "swordfish", "sailfish", "barracuda", "piranha", "eel", "stingray",
    "manta", "ray", "coral", "urchin", "anemone", "barnacle", "plankton",
    "krill", "narwhal", "beluga", "orca", "porpoise", "sturgeon", "carp",
    "bass", "perch", "pike", "fish", "sealion", "sponge"
};

static const char *const ANIMAL_FALLBACK[] = {
    "lion", "tiger", "elephant", "giraffe", "zebra", "horse", "pony",
    "donkey", "mule", "cow", "bull", "ox", "buffalo", "bison", "goat",
    "sheep", "lamb", "pig", "boar", "deer", "elk", "moose", "reindeer",
    "antelope", "gazelle", "camel", "llama", "alpaca", "dog", "puppy",
    "wolf", "fox", "coyote", "hyena", "jackal", "cat", "kitten", "cheetah",
    "leopard", "jaguar", "panther", "cougar", "puma", "lynx", "bear",
    "panda", "koala", "kangaroo", "wallaby", "monkey", "ape", "gorilla",
    "chimpanzee", "orangutan", "baboon", "lemur", "rabbit", "hare",
    "squirrel", "chipmunk", "mouse", "rat", "hamster", "beaver", "hedgehog",
    "bat", "raccoon", "skunk", "badger", "sloth", "hippo", "hippopotamus",
    "rhino", "rhinoceros", "crocodile", "alligator", "snake", "cobra",
    "python", "lizard", "gecko", "chameleon", "iguana", "frog", "toad"
};

static const char *const COUNTRY_FALLBACK[] = {
    "india", "usa", "canada", "brazil", "argentina", "mexico", "france",
    "germany", "italy", "spain", "portugal", "england", "scotland",
    "ireland", "russia", "china", "japan", "korea", "australia", "egypt",
    "kenya", "nigeria", "morocco", "thailand", "vietnam", "indonesia",
    "malaysia", "singapore", "nepal", "pakistan", "bangladesh", "srilanka",
    "bhutan", "switzerland", "sweden", "norway", "finland", "denmark",
    "netherlands", "belgium", "poland", "greece", "turkey", "israel",
    "uae", "qatar", "chile", "peru", "colombia", "cuba", "jamaica",
    "iceland", "austria", "hungary", "ukraine", "romania", "philippines"
};

static const char *const SPORT_FALLBACK[] = {
    "cricket", "football", "soccer", "basketball", "tennis", "badminton",
    "hockey", "baseball", "volleyball", "golf", "rugby", "boxing",
    "wrestling", "swimming", "cycling", "running", "archery", "fencing",
    "karate", "judo", "taekwondo", "chess", "carrom", "kabaddi", "khokho",
    "squash", "bowling", "billiards", "snooker", "surfing", "skiing",
    "snowboarding", "skating", "gymnastics", "rowing", "sailing", "diving",
    "polo", "lacrosse", "handball", "softball", "dodgeball", "marathon"
};

static const char *const BIRD_FALLBACK[] = {
    "eagle", "hawk", "falcon", "owl", "crow", "raven", "sparrow", "pigeon",
    "dove", "parrot", "peacock", "swan", "duck", "goose", "chicken",
    "rooster", "turkey", "flamingo", "pelican", "stork", "crane", "heron",
    "kingfisher", "woodpecker", "robin", "bluejay", "cardinal", "canary",
    "finch", "swallow", "magpie", "cuckoo", "nightingale", "lark", "toucan",
    "macaw", "cockatoo", "ostrich", "emu", "kiwi", "albatross", "seagull",
    "puffin", "vulture", "condor", "kite", "myna", "koel"
};

static const char *const PLANET_FALLBACK[] = {
    "mercury", "venus", "earth", "mars", "jupiter", "saturn", "uranus",
    "neptune", "pluto", "ceres", "eris", "haumea", "makemake", "moon",
    "europa", "titan", "ganymede", "callisto", "triton", "phobos", "deimos",
    "io", "charon", "enceladus", "oberon", "titania", "ariel", "umbriel",
    "rhea", "dione", "tethys", "sun", "polaris", "sirius", "vega", "rigel"
};

static const char *const INSTRUMENT_FALLBACK[] = {
    "guitar", "piano", "violin", "drums", "drum", "flute", "trumpet",
    "saxophone", "cello", "viola", "harp", "clarinet", "oboe", "bassoon",
    "trombone", "tuba", "banjo", "ukulele", "mandolin", "sitar", "tabla",
    "veena", "sarod", "santoor", "harmonium", "dhol", "dholak", "mridangam",
    "shehnai", "bansuri", "tanpura", "accordion", "organ", "keyboard",
    "synthesizer", "xylophone", "marimba", "tambourine", "triangle",
    "cymbals", "gong", "bongos", "harmonica", "recorder", "fiddle", "bass"
};

#define ARRAY_COUNT(arr) ((int)(sizeof(arr) / sizeof((arr)[0])))

static Category CATEGORIES[NUM_CATEGORIES] = {
    {"Fruits",      "apple, banana, orange, mango",     "words/fruits.txt",      FRUIT_FALLBACK,      ARRAY_COUNT(FRUIT_FALLBACK),      NULL, 0, 0, 0},
    {"Vegetables",  "tomato, carrot, potato, spinach",  "words/vegetables.txt",  VEGETABLE_FALLBACK,  ARRAY_COUNT(VEGETABLE_FALLBACK),  NULL, 0, 0, 0},
    {"Vehicles",    "car, bus, bicycle, airplane",      "words/vehicles.txt",    VEHICLE_FALLBACK,    ARRAY_COUNT(VEHICLE_FALLBACK),    NULL, 0, 0, 0},
    {"Colors",      "red, blue, green, yellow",         "words/colors.txt",      COLOR_FALLBACK,      ARRAY_COUNT(COLOR_FALLBACK),      NULL, 0, 0, 0},
    {"Aquatic",     "shark, dolphin, octopus, whale",   "words/aquatic.txt",     AQUATIC_FALLBACK,    ARRAY_COUNT(AQUATIC_FALLBACK),    NULL, 0, 0, 0},
    {"Animals",     "lion, tiger, elephant, giraffe",   "words/animals.txt",     ANIMAL_FALLBACK,     ARRAY_COUNT(ANIMAL_FALLBACK),     NULL, 0, 0, 0},
    {"Countries",   "india, japan, france, brazil",     "words/countries.txt",   COUNTRY_FALLBACK,    ARRAY_COUNT(COUNTRY_FALLBACK),    NULL, 0, 0, 0},
    {"Sports",      "cricket, football, chess, tennis", "words/sports.txt",      SPORT_FALLBACK,      ARRAY_COUNT(SPORT_FALLBACK),      NULL, 0, 0, 0},
    {"Birds",       "eagle, sparrow, parrot, peacock",  "words/birds.txt",       BIRD_FALLBACK,       ARRAY_COUNT(BIRD_FALLBACK),       NULL, 0, 0, 0},
    {"Space",       "mars, earth, jupiter, titan",      "words/planets.txt",     PLANET_FALLBACK,     ARRAY_COUNT(PLANET_FALLBACK),     NULL, 0, 0, 0},
    {"Instruments", "guitar, piano, sitar, flute",      "words/instruments.txt", INSTRUMENT_FALLBACK, ARRAY_COUNT(INSTRUMENT_FALLBACK), NULL, 0, 0, 0}
};

/* ---------- Portable Terminal & String Utilities ---------- */

/* Clears the terminal screen cleanly without blank-line gaps. */
static void clearScreen(void) {
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

static char *dupString(const char *s) {
    size_t len = strlen(s);
    char *copy = (char *)malloc(len + 1);
    if (copy != NULL) {
        memcpy(copy, s, len + 1);
    }
    return copy;
}

static void trimLine(char *buffer) {
    size_t len = strlen(buffer);
    size_t start = 0;
    while (len > 0 && isspace((unsigned char)buffer[len - 1])) {
        buffer[len - 1] = '\0';
        len--;
    }
    while (buffer[start] != '\0' && isspace((unsigned char)buffer[start])) {
        start++;
    }
    if (start > 0) {
        memmove(buffer, buffer + start, len - start + 1);
    }
}

static int readTrimmedLine(char *buffer, int size) {
    size_t len;
    int ch;
    if (fgets(buffer, size, stdin) == NULL) {
        return 0;
    }
    len = strlen(buffer);
    if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
    } else {
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
    }
    trimLine(buffer);
    return 1;
}

static void sanitizePlayerName(char *name) {
    size_t i;
    for (i = 0; name[i] != '\0'; i++) {
        if (name[i] == '|') {
            name[i] = ' ';
        }
    }
    trimLine(name);
}

static void toLowerCopy(char *dst, const char *src, int dstSize) {
    int i = 0;
    while (src[i] != '\0' && i + 1 < dstSize) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

static int equalsIgnoreCase(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

static int isSingleWord(const char *text) {
    size_t i;
    if (text[0] == '\0') {
        return 0;
    }
    for (i = 0; text[i] != '\0'; i++) {
        if (!isalpha((unsigned char)text[i])) {
            return 0;
        }
    }
    return 1;
}

static void pauseForEnter(const char *prompt) {
    char temp[16];
    printf("%s", prompt);
    fflush(stdout);
    readTrimmedLine(temp, (int)sizeof(temp));
}

/* ---------- Levenshtein Typo Distance ---------- */

static int min3(int a, int b, int c) {
    int m = (a < b) ? a : b;
    return (m < c) ? m : c;
}

static int editDistanceIgnoreCase(const char *a, const char *b) {
    int lenA = (int)strlen(a);
    int lenB = (int)strlen(b);
    int prev[MAX_LEN];
    int curr[MAX_LEN];
    int i, j, cost;

    if (lenA >= MAX_LEN) {
        lenA = MAX_LEN - 1;
    }
    if (lenB >= MAX_LEN) {
        lenB = MAX_LEN - 1;
    }

    for (j = 0; j <= lenB; j++) {
        prev[j] = j;
    }
    for (i = 1; i <= lenA; i++) {
        curr[0] = i;
        for (j = 1; j <= lenB; j++) {
            cost = (tolower((unsigned char)a[i - 1]) ==
                    tolower((unsigned char)b[j - 1])) ? 0 : 1;
            curr[j] = min3(prev[j] + 1, curr[j - 1] + 1, prev[j - 1] + cost);
        }
        for (j = 0; j <= lenB; j++) {
            prev[j] = curr[j];
        }
    }
    return prev[lenB];
}

/* ---------- Dynamic Category Word Lists ---------- */

static int addWordToCategory(Category *cat, const char *rawWord) {
    char lower[MAX_LEN];
    char *copy;
    char **grown;
    int i, newCap;

    toLowerCopy(lower, rawWord, MAX_LEN);
    if (!isSingleWord(lower)) {
        return 0;
    }
    for (i = 0; i < cat->wordCount; i++) {
        if (strcmp(cat->words[i], lower) == 0) {
            return 0;
        }
    }
    if (cat->wordCount >= cat->wordCap) {
        newCap = (cat->wordCap == 0) ? 64 : cat->wordCap * 2;
        grown = (char **)realloc(cat->words, (size_t)newCap * sizeof(char *));
        if (grown == NULL) {
            return 0;
        }
        cat->words = grown;
        cat->wordCap = newCap;
    }
    copy = dupString(lower);
    if (copy == NULL) {
        return 0;
    }
    cat->words[cat->wordCount++] = copy;
    return 1;
}

static void initCategories(void) {
    char line[MAX_LEN];
    int i, w, ch;
    size_t len;
    FILE *fp;
    Category *cat;

    for (i = 0; i < NUM_CATEGORIES; i++) {
        cat = &CATEGORIES[i];
        fp = fopen(cat->filename, "r");
        if (fp != NULL) {
            while (fgets(line, (int)sizeof(line), fp) != NULL) {
                len = strlen(line);
                if (len > 0 && line[len - 1] != '\n' && !feof(fp)) {
                    while ((ch = fgetc(fp)) != '\n' && ch != EOF) {
                    }
                }
                trimLine(line);
                if (line[0] != '\0' && line[0] != '#') {
                    addWordToCategory(cat, line);
                }
            }
            fclose(fp);
            if (cat->wordCount > 0) {
                cat->loadedFromFile = 1;
            }
        }
        if (cat->wordCount == 0) {
            for (w = 0; w < cat->fallbackCount; w++) {
                addWordToCategory(cat, cat->fallbackWords[w]);
            }
            cat->loadedFromFile = 0;
        }
    }
}

static void freeCategories(void) {
    int i, w;
    for (i = 0; i < NUM_CATEGORIES; i++) {
        for (w = 0; w < CATEGORIES[i].wordCount; w++) {
            free(CATEGORIES[i].words[w]);
        }
        free(CATEGORIES[i].words);
        CATEGORIES[i].words = NULL;
        CATEGORIES[i].wordCount = 0;
        CATEGORIES[i].wordCap = 0;
    }
}

static int wordInCategory(int categoryIndex, const char *word) {
    const Category *cat = &CATEGORIES[categoryIndex];
    int i;
    for (i = 0; i < cat->wordCount; i++) {
        if (equalsIgnoreCase(cat->words[i], word)) {
            return 1;
        }
    }
    return 0;
}

static int findOtherCategory(int currentCategory, const char *word) {
    int c;
    for (c = 0; c < NUM_CATEGORIES; c++) {
        if (c == currentCategory) {
            continue;
        }
        if (wordInCategory(c, word)) {
            return c;
        }
    }
    return -1;
}

static int findClosestWord(int categoryIndex, const char *target, char *outWord, int maxDist) {
    const Category *cat = &CATEGORIES[categoryIndex];
    int bestDist = maxDist + 1;
    const char *bestWord = NULL;
    int i, d;

    for (i = 0; i < cat->wordCount; i++) {
        d = editDistanceIgnoreCase(target, cat->words[i]);
        if (d > 0 && d < bestDist) {
            bestDist = d;
            bestWord = cat->words[i];
        }
    }
    if (bestWord != NULL) {
        strncpy(outWord, bestWord, MAX_LEN - 1);
        outWord[MAX_LEN - 1] = '\0';
        return 1;
    }
    return 0;
}

static int pickRandomCategory(int excludeIndex) {
    int idx;
    if (NUM_CATEGORIES <= 1) {
        return 0;
    }
    do {
        idx = rand() % NUM_CATEGORIES;
    } while (idx == excludeIndex);
    return idx;
}

static const char *pickRandomWord(int categoryIndex) {
    const Category *cat = &CATEGORIES[categoryIndex];
    return cat->words[rand() % cat->wordCount];
}

/* ---------- Persistent Leaderboard (scores.txt) ---------- */

static void sortLeaderboard(LeaderboardEntry *entries, int count) {
    int i, j, swap;
    LeaderboardEntry tmp;
    for (i = 0; i < count - 1; i++) {
        for (j = i + 1; j < count; j++) {
            swap = 0;
            if (entries[j].score > entries[i].score) {
                swap = 1;
            } else if (entries[j].score == entries[i].score &&
                       entries[j].stage > entries[i].stage) {
                swap = 1;
            }
            if (swap) {
                tmp = entries[i];
                entries[i] = entries[j];
                entries[j] = tmp;
            }
        }
    }
}

static int loadLeaderboard(LeaderboardEntry *entries, int maxEntries) {
    FILE *fp;
    char line[256];
    char *p1, *p2, *p3;
    int count = 0;

    fp = fopen(LEADERBOARD_FILE, "r");
    if (fp == NULL) {
        return 0;
    }
    while (count < maxEntries && fgets(line, (int)sizeof(line), fp) != NULL) {
        trimLine(line);
        if (line[0] == '\0') {
            continue;
        }
        p1 = strchr(line, '|');
        if (p1 == NULL) {
            continue;
        }
        p2 = strchr(p1 + 1, '|');
        if (p2 == NULL) {
            continue;
        }
        p3 = strchr(p2 + 1, '|');
        if (p3 == NULL) {
            continue;
        }
        *p1 = '\0';
        *p2 = '\0';
        *p3 = '\0';

        strncpy(entries[count].name, line, NAME_LEN - 1);
        entries[count].name[NAME_LEN - 1] = '\0';
        strncpy(entries[count].label, p1 + 1, LABEL_LEN - 1);
        entries[count].label[LABEL_LEN - 1] = '\0';
        entries[count].stage = atoi(p2 + 1);
        entries[count].score = atoi(p3 + 1);
        count++;
    }
    fclose(fp);
    sortLeaderboard(entries, count);
    return count;
}

static void saveLeaderboard(const LeaderboardEntry *entries, int count) {
    FILE *fp;
    int i;
    fp = fopen(LEADERBOARD_FILE, "w");
    if (fp == NULL) {
        return;
    }
    for (i = 0; i < count; i++) {
        fprintf(fp, "%s|%s|%d|%d\n",
                entries[i].name, entries[i].label,
                entries[i].stage, entries[i].score);
    }
    fclose(fp);
}

static int recordLeaderboardScore(const char *name, const char *label, int stage, int score) {
    LeaderboardEntry entries[MAX_LEADERBOARD + 1];
    int count;
    int madeBoard;

    if (score <= 0) {
        return 0;
    }
    count = loadLeaderboard(entries, MAX_LEADERBOARD);
    strncpy(entries[count].name, name, NAME_LEN - 1);
    entries[count].name[NAME_LEN - 1] = '\0';
    strncpy(entries[count].label, label, LABEL_LEN - 1);
    entries[count].label[LABEL_LEN - 1] = '\0';
    entries[count].stage = stage;
    entries[count].score = score;
    count++;

    sortLeaderboard(entries, count);
    madeBoard = (count <= MAX_LEADERBOARD || entries[MAX_LEADERBOARD].score < score);
    if (count > MAX_LEADERBOARD) {
        count = MAX_LEADERBOARD;
    }
    saveLeaderboard(entries, count);
    return madeBoard;
}

/* ---------- Ranks, Progress Bar & Display Helpers ---------- */

static const char *getRankTitle(int score) {
    if (score >= 160) return "Memory Master";
    if (score >= 100) return "Memory Pro";
    if (score >= 60)  return "Sharp Mind";
    if (score >= 30)  return "Learner";
    return "Novice";
}

static void printProgressBar(int stagesCompleted) {
    int progress = stagesCompleted % STREAK_INTERVAL;
    int left = STREAK_INTERVAL - progress;
    int i;

    printf("  Streak Progress: [");
    for (i = 0; i < STREAK_INTERVAL; i++) {
        putchar((i < progress) ? '#' : '-');
    }
    printf("] %d/%d (%d more to +%d bonus)\n", progress, STREAK_INTERVAL, left, STREAK_BONUS);
}

static void printLives(int lives, int maxLives) {
    int i;
    printf("Lives: ");
    for (i = 0; i < maxLives; i++) {
        putchar((i < lives) ? '*' : '-');
    }
    printf(" (%d/%d)", lives, maxLives);
}

static void printSequence(char items[][MAX_LEN], const int itemCats[], int count, int showCategories) {
    int i;
    for (i = 0; i < count; i++) {
        if (showCategories) {
            printf("%s(%s)", items[i], CATEGORIES[itemCats[i]].name);
        } else {
            printf("%s", items[i]);
        }
        if (i < count - 1) {
            printf(" -> ");
        }
    }
    printf("\n");
}

static int alreadyEntered(char items[][MAX_LEN], int count, const char *word) {
    int i;
    for (i = 0; i < count; i++) {
        if (equalsIgnoreCase(items[i], word)) {
            return 1;
        }
    }
    return 0;
}

/* ---------- Screens & Menus ---------- */

static void showLeaderboardScreen(void) {
    LeaderboardEntry entries[MAX_LEADERBOARD];
    int count = loadLeaderboard(entries, MAX_LEADERBOARD);
    int i;

    clearScreen();
    printf("========================================================\n");
    printf("                  TOP 10 LEADERBOARD\n");
    printf("========================================================\n\n");

    if (count == 0) {
        printf("  No saved scores yet. Play a round to get on the board!\n");
    } else {
        printf("  #   %-14s %-18s %6s %7s\n",
               "Player", "Category / Mode", "Stage", "Score");
        printf("  ------------------------------------------------------\n");
        for (i = 0; i < count; i++) {
            printf("  %-2d  %-14s %-18s %6d %7d\n",
                   i + 1, entries[i].name, entries[i].label,
                   entries[i].stage, entries[i].score);
        }
    }

    printf("\nSaved in %s\n\n", LEADERBOARD_FILE);
    pauseForEnter("Press Enter to return to menu...");
}

static void showStatsScreen(const SessionStats *stats) {
    double avgStages = 0.0;
    double accuracy = 0.0;
    int fileCount = 0;
    int i;

    clearScreen();
    printf("==============================================\n");
    printf("               SESSION STATS\n");
    printf("==============================================\n\n");

    if (stats->gamesPlayed > 0) {
        avgStages = (double)stats->totalStagesCleared / stats->gamesPlayed;
    }
    if (stats->totalRecallsAttempted > 0) {
        accuracy = (100.0 * stats->totalRecallsCorrect) / stats->totalRecallsAttempted;
    }

    printf("  Games Played     : %d\n", stats->gamesPlayed);
    printf("  Stages Cleared   : %d\n", stats->totalStagesCleared);
    printf("  Avg Stages/Game  : %.1f\n", avgStages);
    printf("  Recall Accuracy  : %.1f%% (%d/%d)\n",
           accuracy, stats->totalRecallsCorrect, stats->totalRecallsAttempted);
    printf("  Session Best     : %d\n\n", stats->bestScore);

    for (i = 0; i < NUM_CATEGORIES; i++) {
        if (CATEGORIES[i].loadedFromFile) {
            fileCount++;
        }
    }
    printf("Word lists: %d/%d loaded from words/*.txt (rest use built-in fallback)\n\n",
           fileCount, NUM_CATEGORIES);
    pauseForEnter("Press Enter to return to menu...");
}

/* Returns 1 = START, 0 = EXIT */
static int showMainMenu(const SessionStats *stats) {
    char input[MAX_LEN];
    int showInvalid = 0;

    while (1) {
        clearScreen();
        printf("==============================================\n");
        printf("             MEMORY CHAIN GAME\n");
        printf("      Test Your Memory & Learning Power!\n");
        printf("==============================================\n\n");
        printf("  1. START       - Start a new game\n");
        printf("  2. LEADERBOARD - View top 10 saved scores\n");
        printf("  3. STATS       - View session stats & word lists\n");
        printf("  4. EXIT        - Quit the game\n");

        if (stats->bestScore > 0) {
            printf("\n  Session Best: %d (%s)\n",
                   stats->bestScore, getRankTitle(stats->bestScore));
        }

        printf("\n----------------------------------------------\n");
        printf("  Recall all previous words in order, then add\n");
        printf("  ONE new valid word (+%d pts/stage).\n", SCORE_PER_STAGE);
        printf("  Type HINT once during recall (-%d pts).\n", HINT_COST);
        printf("----------------------------------------------\n");
        if (showInvalid) {
            printf("Invalid choice. Type START, LEADERBOARD, STATS, or EXIT.\n");
        }
        printf("Your choice: ");
        fflush(stdout);

        if (!readTrimmedLine(input, MAX_LEN)) {
            return 0;
        }
        if (equalsIgnoreCase(input, "START") || strcmp(input, "1") == 0) {
            return 1;
        }
        if (equalsIgnoreCase(input, "LEADERBOARD") || equalsIgnoreCase(input, "SCORES") || strcmp(input, "2") == 0) {
            showLeaderboardScreen();
            showInvalid = 0;
            continue;
        }
        if (equalsIgnoreCase(input, "STATS") || strcmp(input, "3") == 0) {
            showStatsScreen(stats);
            showInvalid = 0;
            continue;
        }
        if (equalsIgnoreCase(input, "EXIT") || strcmp(input, "4") == 0) {
            return 0;
        }
        showInvalid = 1;
    }
}

static int chooseDifficulty(void) {
    char input[MAX_LEN];
    char *endPtr = NULL;
    long choice;
    int i;
    int showInvalid = 0;

    while (1) {
        clearScreen();
        printf("==============================================\n");
        printf("             SELECT DIFFICULTY\n");
        printf("==============================================\n\n");
        for (i = 0; i < NUM_DIFFICULTIES; i++) {
            printf("  %d. %-8s - %s\n",
                   i + 1, DIFFICULTIES[i].name, DIFFICULTIES[i].desc);
        }
        if (showInvalid) {
            printf("\nPlease enter a number from 1 to %d.\n", NUM_DIFFICULTIES);
        }
        printf("\nYour choice (1-%d): ", NUM_DIFFICULTIES);
        fflush(stdout);

        if (!readTrimmedLine(input, MAX_LEN)) {
            return -1;
        }
        choice = strtol(input, &endPtr, 10);
        if (endPtr != input && *endPtr == '\0' && choice >= 1 && choice <= NUM_DIFFICULTIES) {
            return (int)(choice - 1);
        }
        for (i = 0; i < NUM_DIFFICULTIES; i++) {
            if (equalsIgnoreCase(input, DIFFICULTIES[i].name)) {
                return i;
            }
        }
        showInvalid = 1;
    }
}

static int chooseMode(void) {
    char input[MAX_LEN];
    char *endPtr = NULL;
    long choice;
    int i;
    int showInvalid = 0;

    while (1) {
        clearScreen();
        printf("==============================================\n");
        printf("              SELECT GAME MODE\n");
        printf("==============================================\n\n");
        for (i = 0; i < NUM_MODES; i++) {
            printf("  %d. %-14s - %s\n",
                   i + 1, MODES[i].name, MODES[i].desc);
        }
        if (showInvalid) {
            printf("\nPlease enter a number from 1 to %d.\n", NUM_MODES);
        }
        printf("\nYour choice (1-%d): ", NUM_MODES);
        fflush(stdout);

        if (!readTrimmedLine(input, MAX_LEN)) {
            return -1;
        }
        choice = strtol(input, &endPtr, 10);
        if (endPtr != input && *endPtr == '\0' && choice >= 1 && choice <= NUM_MODES) {
            return (int)(choice - 1);
        }
        showInvalid = 1;
    }
}

static int chooseCategory(void) {
    char input[MAX_LEN];
    char *endPtr = NULL;
    long choice;
    int i;
    int showInvalid = 0;

    while (1) {
        clearScreen();
        printf("==============================================\n");
        printf("              SELECT A CATEGORY\n");
        printf("==============================================\n\n");
        for (i = 0; i < NUM_CATEGORIES; i++) {
            printf("  %2d. %-12s (%3d words)  e.g., %s\n",
                   i + 1, CATEGORIES[i].name, CATEGORIES[i].wordCount, CATEGORIES[i].examples);
        }
        if (showInvalid) {
            printf("\nInvalid category. Enter a number from 1 to %d.\n", NUM_CATEGORIES);
        }
        printf("\nEnter category number (1-%d) or name: ", NUM_CATEGORIES);
        fflush(stdout);

        if (!readTrimmedLine(input, MAX_LEN)) {
            return -1;
        }
        choice = strtol(input, &endPtr, 10);
        if (endPtr != input && *endPtr == '\0' && choice >= 1 && choice <= NUM_CATEGORIES) {
            return (int)(choice - 1);
        }
        for (i = 0; i < NUM_CATEGORIES; i++) {
            if (equalsIgnoreCase(input, CATEGORIES[i].name)) {
                return i;
            }
        }
        showInvalid = 1;
    }
}

static int promptPlayerName(const char *prompt, char *outName, const char *defaultName) {
    printf("%s", prompt);
    fflush(stdout);
    if (!readTrimmedLine(outName, NAME_LEN)) {
        return 0;
    }
    sanitizePlayerName(outName);
    if (outName[0] == '\0') {
        strncpy(outName, defaultName, NAME_LEN - 1);
        outName[NAME_LEN - 1] = '\0';
    }
    return 1;
}

/* ---------- Core Game Loop ---------- */

static void playRound(int modeIdx, int diffIdx, int startCategoryIdx,
                      const char *player1, const char *player2,
                      SessionStats *stats) {
    const DifficultyConfig *diff = &DIFFICULTIES[diffIdx];
    const ModeConfig *mode = &MODES[modeIdx];
    const Category *cat;
    const char *seed;
    const char *activeName;
    const char *recordName;
    const char *winner;
    const char *loser;

    char items[MAX_ITEMS][MAX_LEN];
    int itemCats[MAX_ITEMS];
    char input[MAX_LEN];
    char bannerMsg[320];
    char wrongGuess[MAX_LEN];
    char expectedWord[MAX_LEN];
    char suggestion[MAX_LEN];
    char boardLabel[128];

    int count = 0;
    int stagesCleared = 0;
    int score = 0;
    int lives = diff->lives;
    int hintsLeft[2];
    int currentPlayer = 0;
    int currentCategory = startCategoryIdx;
    int bannerIsWarning = 0;
    int lastSwitchMilestone = 0;
    int wrongPos = -1;
    int otherCatIndex = -1;
    int hasSuggestion = 0;
    int elapsedAtFail = 0;
    int losingPlayer = 0;
    int madeLeaderboard = 0;
    int stage, activeHintIdx, nextCat, retryStage, step, targetIdx;
    int hintUsedForThisPos, elapsed, gained, speedAwarded, streakAwarded;
    time_t stageStart;
    MistakeType mistakeType = MISTAKE_NONE;

    hintsLeft[0] = 1;
    hintsLeft[1] = 1;
    bannerMsg[0] = '\0';
    wrongGuess[0] = '\0';
    expectedWord[0] = '\0';
    suggestion[0] = '\0';

    if (modeIdx == MODE_RANDOM_START) {
        seed = pickRandomWord(currentCategory);
        strncpy(items[0], seed, MAX_LEN - 1);
        items[0][MAX_LEN - 1] = '\0';
        itemCats[0] = currentCategory;
        count = 1;
        sprintf(bannerMsg, "Random start word: \"%s\" - memorize it now!", seed);
    }

    while (count < MAX_ITEMS) {
        stage = stagesCleared + 1;
        cat = &CATEGORIES[currentCategory];
        activeHintIdx = (modeIdx == MODE_TWO_PLAYER) ? currentPlayer : 0;
        activeName = (modeIdx == MODE_TWO_PLAYER)
            ? (currentPlayer == 0 ? player1 : player2) : player1;

        if (modeIdx == MODE_MIXED_SURVIVAL && stagesCleared > 0 &&
            (stagesCleared % STREAK_INTERVAL) == 0 &&
            stagesCleared != lastSwitchMilestone) {
            nextCat = pickRandomCategory(currentCategory);
            if (nextCat != currentCategory) {
                currentCategory = nextCat;
                cat = &CATEGORIES[currentCategory];
                lastSwitchMilestone = stagesCleared;
                if (bannerMsg[0] != '\0') {
                    sprintf(bannerMsg + strlen(bannerMsg), " New category: %s!", cat->name);
                }
            }
        }

        retryStage = 0;
        stageStart = time(NULL);

        clearScreen();
        printf("====================================================\n");
        printf("  Mode: %-14s | Diff: %-6s | Stage: %d\n",
               mode->name, diff->name, stage);
        printf("  Category: %-12s | Score: %-4d | ", cat->name, score);
        printLives(lives, diff->lives);
        printf("\n");
        if (modeIdx == MODE_TWO_PLAYER) {
            printf("  Active Turn: %s | Hints: %d\n",
                   activeName, hintsLeft[activeHintIdx]);
        } else {
            printf("  Player: %-12s | Hints left: %d", activeName, hintsLeft[activeHintIdx]);
            if (diff->timeLimitSec > 0) {
                printf(" | Limit: %ds", diff->timeLimitSec);
            }
            printf("\n");
        }
        printProgressBar(stagesCleared);
        printf("====================================================\n");

        if (bannerMsg[0] != '\0') {
            printf("  [%s]\n\n", bannerMsg);
        } else {
            printf("\n");
        }

        bannerMsg[0] = '\0';
        bannerIsWarning = 0;

        if (stagesCleared == 0 && modeIdx != MODE_RANDOM_START) {
            printf("Examples: %s\n", cat->examples);
            printf("Rule: Enter ONE valid %s word per stage.\n\n", cat->name);
        }

        /* Recall phase */
        if (count > 0) {
            if (modeIdx == MODE_REVERSE) {
                printf("Recall the previous %d word(s) in REVERSE order:\n", count);
            } else {
                printf("Recall the previous %d word(s) in exact order:\n", count);
            }
            if (hintsLeft[activeHintIdx] > 0) {
                printf("(Type HINT once to reveal the first letter for -%d pts)\n", HINT_COST);
            }
            printf("\n");

            for (step = 0; step < count; step++) {
                targetIdx = (modeIdx == MODE_REVERSE) ? (count - 1 - step) : step;
                hintUsedForThisPos = 0;

                while (1) {
                    printf("  %d. ", step + 1);
                    fflush(stdout);

                    if (!readTrimmedLine(input, MAX_LEN)) {
                        mistakeType = MISTAKE_SEQUENCE;
                        wrongPos = step + 1;
                        losingPlayer = currentPlayer;
                        strcpy(wrongGuess, "(no input)");
                        strncpy(expectedWord, items[targetIdx], MAX_LEN - 1);
                        expectedWord[MAX_LEN - 1] = '\0';
                        break;
                    }

                    if (equalsIgnoreCase(input, "HINT") && hintsLeft[activeHintIdx] > 0 && !hintUsedForThisPos) {
                        hintsLeft[activeHintIdx]--;
                        hintUsedForThisPos = 1;
                        score -= HINT_COST;
                        if (score < 0) {
                            score = 0;
                        }
                        printf("     Hint (-%d pts): Starts with '%c' (%d letters)\n",
                               HINT_COST, (char)toupper((unsigned char)items[targetIdx][0]),
                               (int)strlen(items[targetIdx]));
                        continue;
                    }

                    stats->totalRecallsAttempted++;

                    if (isSingleWord(input) && equalsIgnoreCase(input, items[targetIdx])) {
                        stats->totalRecallsCorrect++;
                        break;
                    }

                    mistakeType = MISTAKE_SEQUENCE;
                    wrongPos = step + 1;
                    losingPlayer = currentPlayer;
                    strncpy(wrongGuess, input[0] != '\0' ? input : "(empty)", MAX_LEN - 1);
                    wrongGuess[MAX_LEN - 1] = '\0';
                    strncpy(expectedWord, items[targetIdx], MAX_LEN - 1);
                    expectedWord[MAX_LEN - 1] = '\0';
                    hasSuggestion = (editDistanceIgnoreCase(wrongGuess, expectedWord) <= TYPO_MAX_DIST);
                    if (hasSuggestion) {
                        strncpy(suggestion, expectedWord, MAX_LEN - 1);
                        suggestion[MAX_LEN - 1] = '\0';
                    }
                    break;
                }

                if (mistakeType != MISTAKE_NONE) {
                    break;
                }
            }
        }

        if (mistakeType != MISTAKE_NONE) {
            lives--;
            if (lives > 0) {
                sprintf(bannerMsg,
                        "Life lost! Wrong at #%d (got \"%s\", expected \"%s\"). Try again!",
                        wrongPos, wrongGuess, expectedWord);
                bannerIsWarning = 1;
                mistakeType = MISTAKE_NONE;
                hasSuggestion = 0;
                retryStage = 1;
            } else {
                break;
            }
        }

        if (retryStage) {
            continue;
        }

        if (count > 0) {
            printf("\nCorrect sequence!\n\n");
        }

        /* New word entry phase */
        printf("Enter NEW %s word #%d: ", cat->name, count + 1);
        fflush(stdout);

        if (!readTrimmedLine(input, MAX_LEN)) {
            mistakeType = MISTAKE_FORMAT;
            losingPlayer = currentPlayer;
            strcpy(wrongGuess, "(no input)");
            break;
        }

        elapsed = (int)difftime(time(NULL), stageStart);
        if (diff->timeLimitSec > 0 && elapsed > diff->timeLimitSec) {
            mistakeType = MISTAKE_TIMEOUT;
            losingPlayer = currentPlayer;
            elapsedAtFail = elapsed;
            lives--;
            if (lives > 0) {
                sprintf(bannerMsg,
                        "Life lost! Time up (%ds > %ds limit). Be faster!",
                        elapsed, diff->timeLimitSec);
                bannerIsWarning = 1;
                mistakeType = MISTAKE_NONE;
                continue;
            }
            break;
        }

        if (!isSingleWord(input)) {
            strncpy(wrongGuess, input[0] != '\0' ? input : "(empty)", MAX_LEN - 1);
            wrongGuess[MAX_LEN - 1] = '\0';
            mistakeType = MISTAKE_FORMAT;
            losingPlayer = currentPlayer;
            lives--;
            if (lives > 0) {
                sprintf(bannerMsg,
                        "Life lost! \"%s\" is not a single alphabetic word.", wrongGuess);
                bannerIsWarning = 1;
                mistakeType = MISTAKE_NONE;
                continue;
            }
            break;
        }

        if (alreadyEntered(items, count, input)) {
            strncpy(wrongGuess, input, MAX_LEN - 1);
            wrongGuess[MAX_LEN - 1] = '\0';
            mistakeType = MISTAKE_DUPLICATE;
            losingPlayer = currentPlayer;
            lives--;
            if (lives > 0) {
                sprintf(bannerMsg,
                        "Life lost! \"%s\" was already used in this chain.", wrongGuess);
                bannerIsWarning = 1;
                mistakeType = MISTAKE_NONE;
                continue;
            }
            break;
        }

        if (!wordInCategory(currentCategory, input)) {
            otherCatIndex = findOtherCategory(currentCategory, input);
            strncpy(wrongGuess, input, MAX_LEN - 1);
            wrongGuess[MAX_LEN - 1] = '\0';
            if (otherCatIndex >= 0) {
                mistakeType = MISTAKE_CATEGORY;
                hasSuggestion = 0;
            } else {
                mistakeType = MISTAKE_UNKNOWN_WORD;
                hasSuggestion = findClosestWord(currentCategory, input, suggestion, TYPO_MAX_DIST);
            }
            losingPlayer = currentPlayer;
            lives--;
            if (lives > 0) {
                if (mistakeType == MISTAKE_CATEGORY) {
                    sprintf(bannerMsg,
                            "Life lost! \"%s\" belongs to %s, not %s.",
                            wrongGuess, CATEGORIES[otherCatIndex].name, cat->name);
                } else if (hasSuggestion) {
                    sprintf(bannerMsg,
                            "Life lost! \"%s\" not in %s. Did you mean \"%s\"?",
                            wrongGuess, cat->name, suggestion);
                } else {
                    sprintf(bannerMsg,
                            "Life lost! \"%s\" is not a valid %s word.",
                            wrongGuess, cat->name);
                }
                bannerIsWarning = 1;
                mistakeType = MISTAKE_NONE;
                hasSuggestion = 0;
                continue;
            }
            break;
        }

        toLowerCopy(items[count], input, MAX_LEN);
        itemCats[count] = currentCategory;
        count++;
        stagesCleared++;

        gained = SCORE_PER_STAGE;
        speedAwarded = 0;
        streakAwarded = 0;

        if (diff->speedTargetSec > 0 && elapsed <= diff->speedTargetSec) {
            gained += SPEED_BONUS;
            speedAwarded = SPEED_BONUS;
        }
        if ((stagesCleared % STREAK_INTERVAL) == 0) {
            gained += STREAK_BONUS;
            streakAwarded = STREAK_BONUS;
        }
        score += gained;

        if (speedAwarded > 0 && streakAwarded > 0) {
            sprintf(bannerMsg,
                    "Stage %d cleared! +%d pts | +%d speed | +%d streak!",
                    stagesCleared, SCORE_PER_STAGE, speedAwarded, streakAwarded);
        } else if (streakAwarded > 0) {
            sprintf(bannerMsg,
                    "Stage %d cleared! +%d pts | +%d streak bonus!",
                    stagesCleared, SCORE_PER_STAGE, streakAwarded);
        } else if (speedAwarded > 0) {
            sprintf(bannerMsg,
                    "Stage %d cleared in %ds! +%d pts | +%d speed bonus!",
                    stagesCleared, elapsed, SCORE_PER_STAGE, speedAwarded);
        } else {
            sprintf(bannerMsg,
                    "Stage %d cleared! +%d points!",
                    stagesCleared, SCORE_PER_STAGE);
        }

        if (modeIdx == MODE_TWO_PLAYER) {
            currentPlayer = 1 - currentPlayer;
        }
    }

    (void)bannerIsWarning;

    stats->gamesPlayed++;
    stats->totalStagesCleared += stagesCleared;
    if (score > stats->bestScore) {
        stats->bestScore = score;
    }

    if (modeIdx == MODE_MIXED_SURVIVAL) {
        sprintf(boardLabel, "Mixed/%s", diff->name);
    } else if (modeIdx == MODE_REVERSE) {
        sprintf(boardLabel, "%s/Rev", CATEGORIES[startCategoryIdx].name);
    } else if (modeIdx == MODE_TWO_PLAYER) {
        sprintf(boardLabel, "%s/2P", CATEGORIES[startCategoryIdx].name);
    } else {
        sprintf(boardLabel, "%s/%s",
                CATEGORIES[startCategoryIdx].name, diff->name);
    }
    recordName = (modeIdx == MODE_TWO_PLAYER)
        ? (losingPlayer == 0 ? player2 : player1) : player1;
    madeLeaderboard = recordLeaderboardScore(recordName, boardLabel, stagesCleared, score);

    clearScreen();
    printf("====================================================\n");
    if (mistakeType == MISTAKE_NONE) {
        printf("                 CONGRATULATIONS!\n");
    } else {
        printf("                    GAME OVER!\n");
    }
    printf("====================================================\n\n");

    if (modeIdx == MODE_TWO_PLAYER && mistakeType != MISTAKE_NONE) {
        loser = (losingPlayer == 0) ? player1 : player2;
        winner = (losingPlayer == 0) ? player2 : player1;
        printf("  Winner: %s! (%s made a mistake)\n\n", winner, loser);
    }

    switch (mistakeType) {
        case MISTAKE_SEQUENCE:
            printf("Wrong sequence at position #%d!\n", wrongPos);
            printf("  You entered : %s\n", wrongGuess);
            printf("  Expected    : %s\n", expectedWord);
            if (hasSuggestion) {
                printf("  (Close! Did you mean \"%s\"?)\n", suggestion);
            }
            printf("\n");
            break;
        case MISTAKE_FORMAT:
            printf("Invalid input!\n");
            printf("  You entered : %s\n", wrongGuess);
            printf("  Each stage accepts exactly ONE alphabetic word.\n\n");
            break;
        case MISTAKE_DUPLICATE:
            printf("Duplicate word!\n");
            printf("  \"%s\" was already used in this round.\n\n", wrongGuess);
            break;
        case MISTAKE_CATEGORY:
            printf("Wrong category!\n");
            printf("  \"%s\" belongs to %s, not %s.\n\n",
                   wrongGuess, CATEGORIES[otherCatIndex].name, CATEGORIES[currentCategory].name);
            break;
        case MISTAKE_UNKNOWN_WORD:
            printf("Invalid %s word!\n", CATEGORIES[currentCategory].name);
            printf("  \"%s\" is not recognized in the %s list.\n",
                   wrongGuess, CATEGORIES[currentCategory].name);
            if (hasSuggestion) {
                printf("  Did you mean \"%s\"?\n", suggestion);
            }
            printf("\n");
            break;
        case MISTAKE_TIMEOUT:
            printf("Time's up!\n");
            printf("  Elapsed: %ds (limit was %ds).\n\n", elapsedAtFail, diff->timeLimitSec);
            break;
        case MISTAKE_NONE:
            printf("You reached the maximum of %d words!\n\n", MAX_ITEMS);
            break;
    }

    printf("Mode             : %s (%s)\n", mode->name, diff->name);
    printf("Stages Cleared   : %d\n", stagesCleared);
    printf("Final Score      : %d\n", score);
    printf("Rank Earned      : %s\n", getRankTitle(score));
    if (madeLeaderboard) {
        printf("NEW! Saved to Top 10 Leaderboard (%s)!\n", LEADERBOARD_FILE);
    }

    if (count > 0) {
        printf("\nValid Sequence (%d word(s)):\n  ", count);
        printSequence(items, itemCats, count, (modeIdx == MODE_MIXED_SURVIVAL));
    }
    printf("\n====================================================\n");
}

int main(void) {
    SessionStats stats;
    char player1[NAME_LEN];
    char player2[NAME_LEN];
    char input[MAX_LEN];
    int diffIdx, modeIdx, startCatIdx;

    stats.gamesPlayed = 0;
    stats.totalStagesCleared = 0;
    stats.totalRecallsAttempted = 0;
    stats.totalRecallsCorrect = 0;
    stats.bestScore = 0;

    strcpy(player1, "Player1");
    strcpy(player2, "Player2");

    srand((unsigned int)time(NULL));
    initCategories();

    while (1) {
        if (!showMainMenu(&stats)) {
            printf("\nThanks for playing Memory Chain Game!\n");
            break;
        }

        diffIdx = chooseDifficulty();
        if (diffIdx < 0) {
            break;
        }

        modeIdx = chooseMode();
        if (modeIdx < 0) {
            break;
        }

        if (modeIdx == MODE_MIXED_SURVIVAL) {
            startCatIdx = rand() % NUM_CATEGORIES;
        } else {
            startCatIdx = chooseCategory();
            if (startCatIdx < 0) {
                break;
            }
        }

        clearScreen();
        printf("==============================================\n");
        printf("              PLAYER SETUP\n");
        printf("==============================================\n\n");
        if (!promptPlayerName("Enter Player 1 name (blank for Player1): ", player1, "Player1")) {
            break;
        }
        if (modeIdx == MODE_TWO_PLAYER) {
            if (!promptPlayerName("Enter Player 2 name (blank for Player2): ", player2, "Player2")) {
                break;
            }
        }

        playRound(modeIdx, diffIdx, startCatIdx, player1, player2, &stats);

        printf("\nPlay again? (Y/N): ");
        fflush(stdout);
        if (!readTrimmedLine(input, MAX_LEN)) {
            break;
        }
        if (tolower((unsigned char)input[0]) != 'y') {
            printf("\nThanks for playing Memory Chain Game! Best Score: %d (%s)\n",
                   stats.bestScore, getRankTitle(stats.bestScore));
            break;
        }
    }

    freeCategories();
    return 0;
}
