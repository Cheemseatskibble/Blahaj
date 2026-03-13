/*
 * BLAHAJ.EXE - Blahaj Shark Tomodachi
 * A DOS-style virtual pet game featuring IKEA's beloved shark
 *
 * Build: gcc -o blahaj blahaj.c -lm
 * Run:   ./blahaj
 */

#define _DEFAULT_SOURCE  /* for usleep */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <termios.h>
#include <sys/select.h>
#include <math.h>

/* ======== DOS COLOR DEFINES ======== */
#define CLR   "\033[0m"
#define BOLD  "\033[1m"
#define BLINK "\033[5m"

/* DOS CGA-style colors */
#define BLK "\033[30m"
#define RED "\033[31m"
#define GRN "\033[32m"
#define YEL "\033[33m"
#define BLU "\033[34m"
#define MAG "\033[35m"
#define CYN "\033[36m"
#define WHT "\033[37m"

#define BGBLK "\033[40m"
#define BGBLU "\033[44m"
#define BGCYN "\033[46m"
#define BGWHT "\033[47m"

/* ======== GAME CONSTANTS ======== */
#define MAX_STAT    20
#define DECAY_TICK  8   /* seconds between stat decay */
#define SCREEN_W    60
#define SCREEN_H    24

#define SAVE_FILE   ".blahaj.sav"

/* ======== SHARK STATES ======== */
typedef enum {
    MOOD_HAPPY,
    MOOD_CONTENT,
    MOOD_HUNGRY,
    MOOD_SLEEPY,
    MOOD_SAD,
    MOOD_SICK,
    MOOD_DEAD
} Mood;

/* ======== PET STRUCT ======== */
typedef struct {
    char name[20];
    int hunger;     /* 0 = starving, MAX = full */
    int happiness;  /* 0 = miserable, MAX = ecstatic */
    int energy;     /* 0 = exhausted, MAX = hyper */
    int hygiene;    /* 0 = filthy, MAX = sparkling */
    int age_days;
    int alive;
    int sleeping;
    int sick;
    int poop_count;
    time_t born;
    time_t last_update;
    int anim_frame;
} Blahaj;

/* ======== GLOBALS ======== */
static struct termios orig_termios;
static int game_running = 1;

/* ======== TERMINAL HELPERS ======== */
void term_raw_mode(void) {
    struct termios raw;
    tcgetattr(STDIN_FILENO, &orig_termios);
    raw = orig_termios;
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}

void term_restore(void) {
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios);
}

void clear_screen(void) {
    printf("\033[2J\033[H");
}

void goto_xy(int x, int y) {
    printf("\033[%d;%dH", y, x);
}

void hide_cursor(void) {
    printf("\033[?25l");
}

void show_cursor(void) {
    printf("\033[?25h");
}

int kbhit(void) {
    fd_set fds;
    struct timeval tv = {0, 0};
    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    return select(STDIN_FILENO + 1, &fds, NULL, NULL, &tv) > 0;
}

int getch(void) {
    int ch = 0;
    if (read(STDIN_FILENO, &ch, 1) == 1)
        return ch;
    return -1;
}

/* ======== DRAWING HELPERS ======== */
void draw_box(int x, int y, int w, int h) {
    int i;
    goto_xy(x, y);
    printf("%s%s\xDA", BOLD, CYN);  /* top-left corner */
    for (i = 0; i < w - 2; i++) printf("\xC4");
    printf("\xBF");  /* top-right corner */

    for (i = 1; i < h - 1; i++) {
        goto_xy(x, y + i);
        printf("\xB3");
        goto_xy(x + w - 1, y + i);
        printf("\xB3");
    }

    goto_xy(x, y + h - 1);
    printf("\xC0");
    for (i = 0; i < w - 2; i++) printf("\xC4");
    printf("\xD9%s", CLR);
}

void draw_box_double(int x, int y, int w, int h) {
    int i;
    goto_xy(x, y);
    printf("%s%s", BOLD, CYN);
    printf("+");
    for (i = 0; i < w - 2; i++) printf("=");
    printf("+");

    for (i = 1; i < h - 1; i++) {
        goto_xy(x, y + i);
        printf("|");
        goto_xy(x + w - 1, y + i);
        printf("|");
    }

    goto_xy(x, y + h - 1);
    printf("+");
    for (i = 0; i < w - 2; i++) printf("=");
    printf("+%s", CLR);
}

void draw_bar(int x, int y, int val, int max, const char *color) {
    int i;
    int filled = (val * 16) / max;
    goto_xy(x, y);
    printf("%s[", WHT);
    for (i = 0; i < 16; i++) {
        if (i < filled)
            printf("%s%s\xDB", BOLD, color);
        else
            printf("%s\xB0", BLK);
    }
    printf("%s]%s", WHT, CLR);
}

/* ======== SHARK ASCII ART ======== */

/* Normal happy shark - frame 1 */
static const char *shark_happy_1[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  o   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  ^  /",
    "     /_/    /  \\___/",
    "           /  /",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* Normal happy shark - frame 2 (tail wag) */
static const char *shark_happy_2[] = {
    "                           ,-.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  o   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  ^  /",
    "     /_/    /  \\___/",
    "           /  /",
    "    ~~~~~~/ _/~~~~~~~~~~",
    "         /_/",
    NULL
};

/* Sleeping shark */
static const char *shark_sleep_1[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  -   \\_\\_/ /",
    "       / _/ \\       \\__/   z",
    "      / /    \\_  ~  /   z",
    "     /_/    /  \\___/  Z",
    "           /  /",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

static const char *shark_sleep_2[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  -   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  ~  /   Z",
    "     /_/    /  \\___/  Z",
    "           /  /     z",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* Hungry shark */
static const char *shark_hungry[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  o   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  o  /",
    "     /_/    /  \\___/",
    "           /  /     ...",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* Sad shark */
static const char *shark_sad[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  ;   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  n  /",
    "     /_/    /  \\___/",
    "           /  /",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* Sick shark */
static const char *shark_sick[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  x   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_  ~  /",
    "     /_/    /  \\___/",
    "           /  /  @",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* Dead shark (RIP) */
static const char *shark_dead[] = {
    "",
    "              ___  ",
    "         ___/`   `\\__",
    "        /  _/  x   \\_\\___",
    "       / _/ \\       \\__/",
    "      / /    \\_  n  /",
    "     /_/    /  \\___/",
    "           /  /",
    "  ~~~~~~~~/ _/~~~~~~~~~~~",
    "  -------/_/--- R.I.P ---",
    NULL
};

/* Eating animation */
static const char *shark_eat[] = {
    "                          .--.",
    "              ___        /  _/",
    "         ___/`   `\\__   / _/",
    "        /  _/  o   \\_\\_/ /",
    "       / _/ \\       \\__/",
    "      / /    \\_ >O /",
    "     /_/    /  \\___/",
    "           /  /  *munch*",
    "     ~~~~~/ _/~~~~~~~~~",
    "         /_/",
    NULL
};

/* ======== MOOD DETECTION ======== */
Mood get_mood(Blahaj *b) {
    if (!b->alive) return MOOD_DEAD;
    if (b->sick) return MOOD_SICK;
    if (b->sleeping) return MOOD_SLEEPY;
    if (b->hunger <= 3) return MOOD_HUNGRY;
    if (b->happiness <= 3) return MOOD_SAD;
    if (b->energy <= 3) return MOOD_SLEEPY;
    if (b->happiness >= 14 && b->hunger >= 10) return MOOD_HAPPY;
    return MOOD_CONTENT;
}

const char *mood_str(Mood m) {
    switch (m) {
        case MOOD_HAPPY:   return "Happy! :D";
        case MOOD_CONTENT: return "Content";
        case MOOD_HUNGRY:  return "Hungry...";
        case MOOD_SLEEPY:  return "Sleepy...";
        case MOOD_SAD:     return "Sad :(";
        case MOOD_SICK:    return "Sick!!";
        case MOOD_DEAD:    return "R.I.P.";
    }
    return "???";
}

const char **get_shark_art(Blahaj *b) {
    Mood m = get_mood(b);
    switch (m) {
        case MOOD_HAPPY:
            return (b->anim_frame % 2 == 0) ? shark_happy_1 : shark_happy_2;
        case MOOD_CONTENT:
            return shark_happy_1;
        case MOOD_HUNGRY:
            return shark_hungry;
        case MOOD_SLEEPY:
            return (b->anim_frame % 2 == 0) ? shark_sleep_1 : shark_sleep_2;
        case MOOD_SAD:
            return shark_sad;
        case MOOD_SICK:
            return shark_sick;
        case MOOD_DEAD:
            return shark_dead;
        default:
            return shark_happy_1;
    }
}

/* ======== GAME LOGIC ======== */
void init_blahaj(Blahaj *b, const char *name) {
    strncpy(b->name, name, 19);
    b->name[19] = '\0';
    b->hunger = 15;
    b->happiness = 15;
    b->energy = MAX_STAT;
    b->hygiene = MAX_STAT;
    b->age_days = 0;
    b->alive = 1;
    b->sleeping = 0;
    b->sick = 0;
    b->poop_count = 0;
    b->born = time(NULL);
    b->last_update = time(NULL);
    b->anim_frame = 0;
}

void update_stats(Blahaj *b) {
    time_t now = time(NULL);
    int elapsed = (int)(now - b->last_update);
    int ticks = elapsed / DECAY_TICK;

    if (!b->alive || ticks <= 0) return;

    b->last_update = now;
    b->age_days = (int)(now - b->born) / 86400;

    for (int t = 0; t < ticks; t++) {
        if (b->sleeping) {
            b->energy += 2;
            if (b->energy > MAX_STAT) b->energy = MAX_STAT;
            b->hunger -= 1;
        } else {
            b->hunger -= 1;
            b->happiness -= 1;
            b->energy -= 1;
        }
        b->hygiene -= 1;

        /* Random poop */
        if (rand() % 6 == 0) {
            b->poop_count++;
            b->hygiene -= 2;
        }

        /* Get sick from poor hygiene */
        if (b->hygiene <= 2 && rand() % 3 == 0) {
            b->sick = 1;
        }

        /* Sickness drains stats */
        if (b->sick) {
            b->hunger -= 1;
            b->happiness -= 1;
        }
    }

    /* Clamp values */
    if (b->hunger < 0) b->hunger = 0;
    if (b->happiness < 0) b->happiness = 0;
    if (b->energy < 0) b->energy = 0;
    if (b->hygiene < 0) b->hygiene = 0;
    if (b->hunger > MAX_STAT) b->hunger = MAX_STAT;
    if (b->happiness > MAX_STAT) b->happiness = MAX_STAT;
    if (b->energy > MAX_STAT) b->energy = MAX_STAT;
    if (b->hygiene > MAX_STAT) b->hygiene = MAX_STAT;

    /* Death check */
    if (b->hunger <= 0 && b->happiness <= 0 && b->energy <= 0) {
        b->alive = 0;
    }
}

void feed_blahaj(Blahaj *b) {
    if (!b->alive || b->sleeping) return;
    b->hunger += 5;
    if (b->hunger > MAX_STAT) b->hunger = MAX_STAT;
    b->happiness += 1;
    if (b->happiness > MAX_STAT) b->happiness = MAX_STAT;
}

void play_blahaj(Blahaj *b) {
    if (!b->alive || b->sleeping) return;
    if (b->energy < 3) return;  /* too tired */
    b->happiness += 5;
    if (b->happiness > MAX_STAT) b->happiness = MAX_STAT;
    b->energy -= 2;
    if (b->energy < 0) b->energy = 0;
    b->hunger -= 1;
    if (b->hunger < 0) b->hunger = 0;
}

void clean_blahaj(Blahaj *b) {
    if (!b->alive) return;
    b->hygiene = MAX_STAT;
    b->poop_count = 0;
    if (b->sick && rand() % 2 == 0) {
        b->sick = 0;
    }
}

void medicine_blahaj(Blahaj *b) {
    if (!b->alive) return;
    b->sick = 0;
    b->happiness -= 2;
    if (b->happiness < 0) b->happiness = 0;
}

void toggle_sleep(Blahaj *b) {
    if (!b->alive) return;
    b->sleeping = !b->sleeping;
}

/* ======== SAVE / LOAD ======== */
void save_game(Blahaj *b) {
    FILE *f = fopen(SAVE_FILE, "wb");
    if (f) {
        fwrite("BHAJ", 4, 1, f);
        fwrite(b, sizeof(Blahaj), 1, f);
        fclose(f);
    }
}

int load_game(Blahaj *b) {
    char magic[4];
    FILE *f = fopen(SAVE_FILE, "rb");
    if (!f) return 0;
    if (fread(magic, 4, 1, f) != 1 || memcmp(magic, "BHAJ", 4) != 0) {
        fclose(f);
        return 0;
    }
    if (fread(b, sizeof(Blahaj), 1, f) != 1) {
        fclose(f);
        return 0;
    }
    fclose(f);
    return 1;
}

/* ======== RENDERING ======== */
void draw_title_screen(void) {
    clear_screen();
    printf("%s%s", BGBLK, BLU);

    goto_xy(5, 2);
    printf("%s%s ____  _       _    _   _    _       _ %s", BOLD, CYN, CLR);
    goto_xy(5, 3);
    printf("%s%s| __ )| | __ _| |_ | | | |  / \\     | |%s", BOLD, CYN, CLR);
    goto_xy(5, 4);
    printf("%s%s|  _ \\| |/ _` | |_|| |_| | / _ \\ _  | |%s", BOLD, CYN, CLR);
    goto_xy(5, 5);
    printf("%s%s| |_) | | (_| |  _||  _  |/ ___ \\ |_| |%s", BOLD, CYN, CLR);
    goto_xy(5, 6);
    printf("%s%s|____/|_|\\__,_|_|  |_| |_/_/   \\_\\___/ %s", BOLD, CYN, CLR);

    goto_xy(10, 8);
    printf("%s%s~ S H A R K   T O M O D A C H I ~%s", BOLD, WHT, CLR);

    goto_xy(8, 10);
    printf("%s%sA DOS-Style Virtual Pet Game  v1.0%s", YEL, BOLD, CLR);

    /* Small shark */
    goto_xy(16, 12);
    printf("%s     ___/`   `\\__ %s", BLU, CLR);
    goto_xy(16, 13);
    printf("%s    /  _/  o   \\_\\___ %s", BLU, CLR);
    goto_xy(16, 14);
    printf("%s   / _/ \\       \\__/ %s", BLU, CLR);
    goto_xy(16, 15);
    printf("%s  / /    \\_  ^  / %s", BLU, CLR);
    goto_xy(16, 16);
    printf("%s /_/    /  \\___/ %s", BLU, CLR);

    goto_xy(7, 18);
    printf("%s%s(C) 2026 BLAHAJ SOFT - ALL RIGHTS RESERVED%s", GRN, BOLD, CLR);

    goto_xy(12, 20);
    printf("%s[N]%s New Game   %s[L]%s Load Game   %s[Q]%s Quit",
           BOLD YEL, CLR, BOLD YEL, CLR, BOLD YEL, CLR);

    goto_xy(1, 22);
    fflush(stdout);
}

void draw_name_screen(char *name, int len) {
    clear_screen();
    draw_box_double(3, 2, 54, 7);
    goto_xy(10, 3);
    printf("%s%s WELCOME TO BLAHAJ TOMODACHI! %s", BOLD, CYN, CLR);
    goto_xy(6, 5);
    printf("%sName your new Blahaj:%s", WHT, CLR);
    goto_xy(6, 7);
    printf("%s>%s %.*s_", BOLD YEL, GRN, len, name);
    fflush(stdout);
}

void draw_main_screen(Blahaj *b) {
    const char **art;
    int i;
    Mood mood = get_mood(b);

    clear_screen();

    /* Top bar */
    goto_xy(1, 1);
    printf("%s%s", BGBLK, CLR);
    printf("%s%s BLAHAJ.EXE%s", BOLD, CYN, CLR);
    printf("%s | %s%s%s", WHT, BOLD, b->name, CLR);
    printf("%s | Age: %dD", WHT, b->age_days);
    printf(" | Mood: %s%s%s%s",
           BOLD,
           (mood == MOOD_HAPPY) ? GRN :
           (mood == MOOD_CONTENT) ? WHT :
           (mood == MOOD_SAD || mood == MOOD_SICK) ? RED : YEL,
           mood_str(mood), CLR);
    goto_xy(1, 2);
    for (i = 0; i < SCREEN_W; i++) printf("%s=", CYN);
    printf("%s", CLR);

    /* Shark art */
    art = get_shark_art(b);
    for (i = 0; art[i] != NULL; i++) {
        goto_xy(2, 3 + i);
        if (mood == MOOD_DEAD)
            printf("%s%s%s", RED, art[i], CLR);
        else if (b->sleeping)
            printf("%s%s%s", MAG, art[i], CLR);
        else
            printf("%s%s%s", BLU, art[i], CLR);
    }

    /* Poop indicators */
    if (b->poop_count > 0) {
        goto_xy(4, 12);
        for (i = 0; i < b->poop_count && i < 5; i++)
            printf("%s @~ ", YEL);
        printf("%s", CLR);
    }

    /* Stats panel */
    goto_xy(1, 14);
    for (i = 0; i < SCREEN_W; i++) printf("%s-", CYN);
    printf("%s", CLR);

    goto_xy(2, 15);
    printf("%s%sHUNGER:%s   ", BOLD, WHT, CLR);
    draw_bar(12, 15, b->hunger, MAX_STAT,
             b->hunger <= 5 ? RED : b->hunger <= 10 ? YEL : GRN);
    printf(" %s%d/%d%s", WHT, b->hunger, MAX_STAT, CLR);

    goto_xy(2, 16);
    printf("%s%sHAPPY:%s    ", BOLD, WHT, CLR);
    draw_bar(12, 16, b->happiness, MAX_STAT,
             b->happiness <= 5 ? RED : b->happiness <= 10 ? YEL : GRN);
    printf(" %s%d/%d%s", WHT, b->happiness, MAX_STAT, CLR);

    goto_xy(2, 17);
    printf("%s%sENERGY:%s   ", BOLD, WHT, CLR);
    draw_bar(12, 17, b->energy, MAX_STAT,
             b->energy <= 5 ? RED : b->energy <= 10 ? YEL : MAG);
    printf(" %s%d/%d%s", WHT, b->energy, MAX_STAT, CLR);

    goto_xy(2, 18);
    printf("%s%sHYGIENE:%s  ", BOLD, WHT, CLR);
    draw_bar(12, 18, b->hygiene, MAX_STAT,
             b->hygiene <= 5 ? RED : b->hygiene <= 10 ? YEL : CYN);
    printf(" %s%d/%d%s", WHT, b->hygiene, MAX_STAT, CLR);

    if (b->sick) {
        goto_xy(38, 15);
        printf("%s%s!! SICK !!%s", BOLD, RED, CLR);
    }
    if (b->sleeping) {
        goto_xy(38, 16);
        printf("%s%s* sleeping *%s", BOLD, MAG, CLR);
    }

    /* Bottom menu */
    goto_xy(1, 20);
    for (i = 0; i < SCREEN_W; i++) printf("%s=", CYN);
    printf("%s", CLR);

    goto_xy(2, 21);
    printf(" %s[F]%s Feed  %s[P]%s Play  %s[C]%s Clean  %s[M]%s Medicine",
           BOLD YEL, CLR, BOLD YEL, CLR, BOLD YEL, CLR, BOLD YEL, CLR);

    goto_xy(2, 22);
    printf(" %s[S]%s Sleep  %s[W]%s Save  %s[Q]%s Quit",
           BOLD YEL, CLR, BOLD YEL, CLR, BOLD YEL, CLR);

    if (!b->alive) {
        goto_xy(10, 10);
        printf("%s%s  Your Blahaj has passed away...  %s", BOLD, RED, CLR);
        goto_xy(10, 11);
        printf("%s  Press [N] for a new friend.    %s", WHT, CLR);
    }

    goto_xy(1, SCREEN_H);
    fflush(stdout);
}

/* ======== MINI-GAME: Catch the Fish ======== */
void play_minigame(Blahaj *b) {
    int fish_x, shark_x, score, ticks, ch;
    int fish_dir;

    if (!b->alive || b->sleeping) return;
    if (b->energy < 3) {
        clear_screen();
        goto_xy(10, 10);
        printf("%s%sToo tired to play! Need more energy.%s", BOLD, YEL, CLR);
        fflush(stdout);
        usleep(1500000);
        return;
    }

    shark_x = 25;
    fish_x = 5;
    fish_dir = 1;
    score = 0;
    ticks = 0;

    while (ticks < 200) {
        clear_screen();
        goto_xy(1, 1);
        printf("%s%s=== CATCH THE FISH! === %s Score: %d  Time: %d%s",
               BOLD, CYN, YEL, score, (200 - ticks) / 20, CLR);

        goto_xy(1, 2);
        for (int i = 0; i < SCREEN_W; i++) printf("%s~", BLU);

        /* Draw fish */
        goto_xy(fish_x, 6);
        printf("%s%s><>%s", BOLD, YEL, CLR);

        /* Draw shark mouth */
        goto_xy(shark_x, 6);
        printf("%s%s>O<%s", BOLD, CYN, CLR);

        goto_xy(5, 10);
        printf("%s[A] Left  [D] Right  [Q] Stop%s", WHT, CLR);

        fflush(stdout);

        if (kbhit()) {
            ch = getch();
            if (ch == 'a' || ch == 'A') { shark_x -= 2; if (shark_x < 1) shark_x = 1; }
            if (ch == 'd' || ch == 'D') { shark_x += 2; if (shark_x > 55) shark_x = 55; }
            if (ch == 'q' || ch == 'Q') break;
        }

        /* Move fish */
        fish_x += fish_dir;
        if (fish_x <= 1 || fish_x >= 55) fish_dir = -fish_dir;
        if (ticks % 40 == 0) fish_dir = (rand() % 2) ? 1 : -1;

        /* Collision check */
        if (abs(shark_x - fish_x) <= 2) {
            score++;
            fish_x = rand() % 50 + 3;
            fish_dir = (rand() % 2) ? 1 : -1;
        }

        ticks++;
        usleep(50000);
    }

    /* Apply rewards */
    b->happiness += score * 2;
    if (b->happiness > MAX_STAT) b->happiness = MAX_STAT;
    b->energy -= 2;
    if (b->energy < 0) b->energy = 0;
    b->hunger -= 1;
    if (b->hunger < 0) b->hunger = 0;

    clear_screen();
    goto_xy(10, 8);
    printf("%s%s** GAME OVER **%s", BOLD, CYN, CLR);
    goto_xy(10, 10);
    printf("%sYou caught %s%d%s fish!%s", WHT, BOLD YEL, score, CLR WHT, CLR);
    goto_xy(10, 12);
    printf("%sHappiness +%d!%s", GRN, score * 2, CLR);
    goto_xy(10, 14);
    printf("%sPress any key...%s", WHT, CLR);
    fflush(stdout);

    usleep(500000);
    while (!kbhit()) usleep(50000);
    getch();
}

/* ======== FEEDING ANIMATION ======== */
void feed_animation(void) {
    const char **art = shark_eat;
    for (int frame = 0; frame < 6; frame++) {
        clear_screen();
        goto_xy(1, 1);
        printf("%s%s=== FEEDING TIME ===  *nom nom nom*%s", BOLD, CYN, CLR);

        for (int i = 0; art[i] != NULL; i++) {
            goto_xy(2, 3 + i);
            printf("%s%s%s", BLU, art[i], CLR);
        }

        if (frame % 2 == 0) {
            goto_xy(20, 14);
            printf("%s%s  *munch* *munch*%s", BOLD, YEL, CLR);
        } else {
            goto_xy(20, 14);
            printf("%s%s   *chomp* *gulp*%s", BOLD, YEL, CLR);
        }

        fflush(stdout);
        usleep(300000);
    }
}

/* ======== DEATH SCREEN ======== */
void draw_death_screen(Blahaj *b) {
    clear_screen();

    goto_xy(15, 3);
    printf("%s%s+------------------+%s", BOLD, RED, CLR);
    goto_xy(15, 4);
    printf("%s%s|   R.I.P.         |%s", BOLD, RED, CLR);
    goto_xy(15, 5);
    printf("%s%s|   %-14s |%s", BOLD, RED, b->name, CLR);
    goto_xy(15, 6);
    printf("%s%s|   Age: %3d days   |%s", BOLD, RED, b->age_days, CLR);
    goto_xy(15, 7);
    printf("%s%s+------------------+%s", BOLD, RED, CLR);

    const char **art = shark_dead;
    for (int i = 0; art[i] != NULL; i++) {
        goto_xy(8, 9 + i);
        printf("%s%s%s", RED, art[i], CLR);
    }

    goto_xy(8, 20);
    printf("%sYour Blahaj swims in the great ocean now...%s", WHT, CLR);
    goto_xy(8, 22);
    printf("%s[N]%s New Game  %s[Q]%s Quit",
           BOLD YEL, CLR, BOLD YEL, CLR);

    fflush(stdout);
}

/* ======== MAIN ======== */
int main(void) {
    Blahaj blahaj;
    int ch;
    int state = 0;  /* 0=title, 1=name, 2=game, 3=dead */
    char namebuf[20] = {0};
    int namelen = 0;
    time_t last_anim = 0;

    srand(time(NULL));
    term_raw_mode();
    hide_cursor();

    /* cleanup on exit */
    atexit(term_restore);
    atexit(show_cursor);

    draw_title_screen();

    while (game_running) {
        if (kbhit()) {
            ch = getch();
        } else {
            ch = -1;
        }

        switch (state) {
        case 0: /* Title screen */
            if (ch == 'n' || ch == 'N') {
                state = 1;
                namelen = 0;
                memset(namebuf, 0, sizeof(namebuf));
                show_cursor();
                draw_name_screen(namebuf, namelen);
            } else if (ch == 'l' || ch == 'L') {
                if (load_game(&blahaj)) {
                    blahaj.last_update = time(NULL);
                    state = blahaj.alive ? 2 : 3;
                    if (state == 2)
                        draw_main_screen(&blahaj);
                    else
                        draw_death_screen(&blahaj);
                } else {
                    goto_xy(12, 22);
                    printf("%s%sNo save file found!%s", BOLD, RED, CLR);
                    fflush(stdout);
                }
            } else if (ch == 'q' || ch == 'Q') {
                game_running = 0;
            }
            break;

        case 1: /* Name entry */
            if (ch == '\n' || ch == '\r') {
                if (namelen > 0) {
                    namebuf[namelen] = '\0';
                    init_blahaj(&blahaj, namebuf);
                    hide_cursor();
                    state = 2;
                    draw_main_screen(&blahaj);
                }
            } else if (ch == 127 || ch == 8) { /* backspace */
                if (namelen > 0) {
                    namelen--;
                    namebuf[namelen] = '\0';
                    draw_name_screen(namebuf, namelen);
                }
            } else if (ch >= 32 && ch <= 126 && namelen < 18) {
                namebuf[namelen++] = (char)ch;
                draw_name_screen(namebuf, namelen);
            }
            break;

        case 2: /* Main game */
            update_stats(&blahaj);

            if (!blahaj.alive) {
                state = 3;
                save_game(&blahaj);
                draw_death_screen(&blahaj);
                break;
            }

            if (ch == 'f' || ch == 'F') {
                feed_animation();
                feed_blahaj(&blahaj);
                draw_main_screen(&blahaj);
            } else if (ch == 'p' || ch == 'P') {
                play_minigame(&blahaj);
                draw_main_screen(&blahaj);
            } else if (ch == 'c' || ch == 'C') {
                clean_blahaj(&blahaj);
                draw_main_screen(&blahaj);
            } else if (ch == 'm' || ch == 'M') {
                medicine_blahaj(&blahaj);
                draw_main_screen(&blahaj);
            } else if (ch == 's' || ch == 'S') {
                toggle_sleep(&blahaj);
                draw_main_screen(&blahaj);
            } else if (ch == 'w' || ch == 'W') {
                save_game(&blahaj);
                goto_xy(20, SCREEN_H);
                printf("%s%s** GAME SAVED **%s", BOLD, GRN, CLR);
                fflush(stdout);
            } else if (ch == 'q' || ch == 'Q') {
                save_game(&blahaj);
                game_running = 0;
            }

            /* Animation tick */
            if (time(NULL) - last_anim >= 2) {
                last_anim = time(NULL);
                blahaj.anim_frame++;
                draw_main_screen(&blahaj);
            }
            break;

        case 3: /* Death screen */
            if (ch == 'n' || ch == 'N') {
                state = 1;
                namelen = 0;
                memset(namebuf, 0, sizeof(namebuf));
                show_cursor();
                draw_name_screen(namebuf, namelen);
            } else if (ch == 'q' || ch == 'Q') {
                game_running = 0;
            }
            break;
        }

        usleep(50000); /* ~20fps */
    }

    clear_screen();
    show_cursor();
    goto_xy(1, 1);
    printf("%s%sThanks for playing BLAHAJ.EXE!%s\n", BOLD, CYN, CLR);
    printf("%sSee you next time, friend!%s\n\n", WHT, CLR);

    return 0;
}
