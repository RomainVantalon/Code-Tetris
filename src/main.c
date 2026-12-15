/* ============================================================
 *  Squelette universel d'un jeu SDL2
 *  Init -> [ Evenements -> Mise a jour -> Affichage ] -> Nettoyage
 * ============================================================ */

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <math.h>
#include <SDL2/SDL_ttf.h>

/* ---------- 1. CONSTANTES ---------- */
#define WINDOW_TITLE "Tetris"
#define WIDTH  1024
#define HEIGHT 768
#define CELL 30
#define ROWS 20
#define COLS 10
#define BOARD_X 350
#define DAS  0.15   /* attente avant que la repetition demarre (secondes) */
#define ARR  0.04   /* temps entre deux deplacements pendant la repetition */
#define SOFT 0.04   /* temps entre deux cases pendant la descente rapide (secondes) */

/* ---------- 2. VARIABLES GLOBALES ---------- */
SDL_Window   *window   = NULL;
SDL_Renderer *renderer = NULL;
TTF_Font     *font     = NULL;
int running = 1;         /* 1 = le jeu tourne, 0 = on quitte */
int currentPiece;        //piece actuel (tombante)
int NextPiece;           //Piece suivante(afficher à droite)
int px = 3, py = 0;      /* position de la piece en cours */
double fallTimer = 0;    /* temps accumule depuis la derniere descente */
int level = 1;           /* niveau actuel */
int linesCleared = 0;    /* nombre total de lignes effacees */
double moveTimer = 0;    /* temps ecoule depuis le dernier deplacement lateral */
double moveDelay = DAS;  /* delai a attendre avant le prochain deplacement */
int heldDir = 0;         /* -1 = gauche maintenue, 1 = droite, 0 = aucune */
double softTimer = 0;    /* temps ecoule depuis la derniere case de descente rapide */
int softHeld = 0;        /* 1 = fleche bas maintenue (deja prise en compte) */
enum { STATE_START, STATE_PLAY, STATE_GAMEOVER };
int state = STATE_START;  /* le jeu commence en attente */
int menuChoice = 0;       /* 0 = rejouer, 1 = quitter */
int grid[ROWS][COLS] = {0};   /* 0 = vide, 1 a 7 = numero de la piece posee */

/* ICI : variables propres au jeu (grille, piece en cours, score...) */
typedef struct { int x, y; } Point;
Point pieceI[4] = { {0,0}, {1,0}, {2,0}, {3,0} };
Point pieceO[4] = { {0,0}, {1,0}, {0,1}, {1,1} };
Point pieceT[4] = { {1,0}, {0,1}, {1,1}, {2,1} };
Point pieceS[4] = { {1,0}, {2,0}, {0,1}, {1,1} };
Point pieceZ[4] = { {0,0}, {1,0}, {1,1}, {2,1} };
Point pieceJ[4] = { {0,0}, {0,1}, {1,1}, {2,1} };
Point pieceL[4] = { {2,0}, {0,1}, {1,1}, {2,1} };

Point *shapes[8] = { NULL, pieceI, pieceL, pieceJ, pieceS, pieceZ, pieceT, pieceO };
SDL_Color colors[8] = {
    {  0,   0,   0, 255},   /* 0 : vide */
    {  0, 255, 255, 255},   /* 1 : I */
    {255, 140,   0, 255},   /* 2 : L */
    {  0,  70, 255, 255},   /* 3 : J */
    {  0, 220,   0, 255},   /* 4 : S */
    {230,   0,   0, 255},   /* 5 : Z */
    {200,   0, 200, 255},   /* 6 : T */
    {255, 215,   0, 255}    /* 7 : O */
};

Point models[8][4];   /* copie intacte des 7 pieces, ne tourne jamais */

int SpawnX(int id) {
    int maxX = 0;
    for (int i = 0; i < 4; i++)
        if (shapes[id][i].x > maxX) maxX = shapes[id][i].x;
    int width = maxX + 1;
    return (COLS - width) / 2;
}

void ResetGame(void) {
    memset(grid, 0, sizeof(grid));
    for (int i = 1; i <= 7; i++)
        memcpy(shapes[i], models[i], sizeof(Point) * 4);
    level = 1;
    linesCleared = 0;
    fallTimer = 0;
    moveTimer = 0;
    moveDelay = DAS;
    heldDir = 0;
    currentPiece = rand() % 7 + 1;
    NextPiece = rand() % 7 + 1;
    px = SpawnX(currentPiece);
    py = 0;
}

/* ---------- 3. INITIALISATION ---------- */
/* Renvoie 1 si tout s'est bien passe, 0 sinon */
int Init(void) {
    srand((unsigned int)time(NULL));

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("Erreur SDL_Init : %s\n", SDL_GetError());
        return 0;
    }

    window = SDL_CreateWindow(WINDOW_TITLE,
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              WIDTH, HEIGHT, SDL_WINDOW_SHOWN);
    if (!window) {
        printf("Erreur fenetre : %s\n", SDL_GetError());
        return 0;
    }

    /* PRESENTVSYNC : l'affichage se cale sur l'ecran (~60 images/s) */
    renderer = SDL_CreateRenderer(window, -1,
                                  SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        printf("Erreur renderer : %s\n", SDL_GetError());
        return 0;
    }

    if (TTF_Init() != 0) {
        printf("Erreur TTF_Init : %s\n", TTF_GetError());
        return 0;
    }
    font = TTF_OpenFont("C:/Windows/Fonts/arial.ttf", 28);
    if (!font) {
        printf("Erreur police : %s\n", TTF_GetError());
        return 0;
    }

    /* ICI : initialiser l'etat du jeu (vider la grille, premiere piece...) */
    for (int i = 1; i <= 7; i++){
        memcpy(models[i], shapes[i], sizeof(Point) * 4);
    }
    ResetGame();
    SDL_SetWindowTitle(window, "Tetris - Entree pour jouer");

    return 1;
}

/* ---------- 4. EVENEMENTS (clavier, souris, fermeture) ---------- */
int CanMove(Point shape[4], int x, int y) {
    for (int i = 0; i < 4; i++) {
        int c = x + shape[i].x;
        int r = y + shape[i].y;
        if (c < 0 || c >= COLS || r >= ROWS) return 0;   /* hors du plateau */
        if (r >= 0 && grid[r][c] != 0)       return 0;   /* case occupee */
    }
    return 1;
}

int PieceSize(Point shape[4]) {
    int m = 0;
    for (int i = 0; i < 4; i++) {
        if (shape[i].x > m) m = shape[i].x;
        if (shape[i].y > m) m = shape[i].y;
    }
    return m + 1;
}

void RotateShape(Point src[4], Point dst[4]) {
    int n = PieceSize(src);
    for (int i = 0; i < 4; i++) {
        dst[i].x = (n - 1) - src[i].y;
        dst[i].y = src[i].x;
    }
}

int CanTurn(Point shape[4], int x, int y) {
    Point tmp[4];
    RotateShape(shape, tmp);
    return CanMove(tmp, x, y);
}

void ClearLines(void) {
    for (int r = ROWS - 1; r >= 0; r--) {
        int full = 1;
        for (int c = 0; c < COLS; c++)
            if (grid[r][c] == 0) { full = 0; break; }
        if (full) {
            for (int rr = r; rr > 0; rr--)
                for (int c = 0; c < COLS; c++)
                    grid[rr][c] = grid[rr - 1][c];
            for (int c = 0; c < COLS; c++)
                grid[0][c] = 0;
            linesCleared++;
            level = linesCleared / 10 + 1;
            if (level > 10) level = 10;
            printf("Lignes : %d  Niveau : %d\n", linesCleared, level);
            r++;
        }
    }
}

void LockPiece(void) {
    Point *shape = shapes[currentPiece];
    for (int i = 0; i < 4; i++){
        grid[py + shape[i].y][px + shape[i].x] = currentPiece;
    }
    ClearLines();
}

void SpawnPiece(void) {
    currentPiece = NextPiece;
    memcpy(shapes[currentPiece], models[currentPiece], sizeof(Point) * 4);
    NextPiece = rand() % 7 + 1;
    px = SpawnX(currentPiece);
    py = 0;
    if (!CanMove(shapes[currentPiece], px, py)) {
        printf("Game over !\n");
        state = STATE_GAMEOVER;
        menuChoice = 0;
        SDL_SetWindowTitle(window, "Game over - haut/bas puis Entree");
    }
}

void HandleEvents(void) {
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT:                    /* clic sur la croix */
            running = 0;
            break;

        case SDL_KEYDOWN:
            if (state == STATE_START) {
                if (event.key.keysym.sym == SDLK_RETURN) {
                    state = STATE_PLAY;
                    SDL_SetWindowTitle(window, WINDOW_TITLE);
                } else if (event.key.keysym.sym == SDLK_ESCAPE) {
                    running = 0;
                }
                break;
            }
            if (state == STATE_GAMEOVER) {
                switch (event.key.keysym.sym) {
                case SDLK_UP:   menuChoice = 0; break;
                case SDLK_DOWN: menuChoice = 1; break;
                case SDLK_RETURN:
                    if (menuChoice == 0) {
                        ResetGame();
                        state = STATE_PLAY;
                        SDL_SetWindowTitle(window, WINDOW_TITLE);
                    } else {
                        running = 0;
                    }
                    break;
                case SDLK_ESCAPE: running = 0; break;
                default: break;
                }
                break;
            }
            switch (event.key.keysym.sym) {
            case SDLK_ESCAPE:
                running = 0;
                break;
            /* ICI : SDLK_LEFT, SDLK_RIGHT, SDLK_UP, SDLK_DOWN... */
            case SDLK_UP:
                if (CanTurn(shapes[currentPiece], px, py)) {
                    Point tmp[4];
                    RotateShape(shapes[currentPiece], tmp);
                    memcpy(shapes[currentPiece], tmp, sizeof(Point) * 4);
                }
                printf("Fleche haut\n");
                break;
            case SDLK_SPACE:
                if (event.key.repeat == 0) {
                    while (CanMove(shapes[currentPiece], px, py + 1)) {
                        py++;
                    }
                    LockPiece();
                    SpawnPiece();
                }
                break;
            default:
                break;
            }
            break;

        default:
            break;
        }
    }
}



/* ---------- 5. MISE A JOUR (logique du jeu) ---------- */
void MoveSide(int dir) {
    if (CanMove(shapes[currentPiece], px + dir, py))
        px += dir;
}

double FallDelay(void) {
    return pow(0.8 - (level - 1) * 0.007, level - 1);
}

/* dt = temps ecoule depuis l'image precedente, en secondes */
void Update(double dt) {
    if (state != STATE_PLAY) return;

    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    int dir = 0;
    if (keys[SDL_SCANCODE_LEFT])  dir -= 1;
    if (keys[SDL_SCANCODE_RIGHT]) dir += 1;

    if (dir == 0) {
        heldDir = 0;                 /* plus de touche : on remet a zero */
    } else if (dir != heldDir) {
        heldDir = dir;               /* nouvel appui */
        moveTimer = 0;
        moveDelay = DAS;
        MoveSide(dir);               /* le premier pas est immediat */
    } else {
        moveTimer += dt;             /* touche maintenue */
        if (moveTimer >= moveDelay) {
            moveTimer -= moveDelay;
            moveDelay = ARR;         /* apres le premier delai, on repete vite */
            MoveSide(dir);
        }
    }

    if (!keys[SDL_SCANCODE_DOWN]) {
        softHeld = 0;                /* touche relachee */
    } else {
        if (!softHeld) {
            softHeld = 1;            /* nouvel appui */
            softTimer = SOFT;        /* le premier pas est immediat */
        } else {
            softTimer += dt;         /* touche maintenue */
        }
        if (softTimer >= SOFT) {
            softTimer -= SOFT;
            fallTimer = 0;           /* evite un double pas avec la chute normale */
            if (CanMove(shapes[currentPiece], px, py + 1)) {
                py++;
            } else {
                LockPiece();
                SpawnPiece();
            }
        }
    }

    fallTimer += dt;
    double delay = FallDelay();
    if (fallTimer >= delay) {
        fallTimer -= delay;
        if (CanMove(shapes[currentPiece], px, py + 1)) {
            py++;
        } else {
            LockPiece();
            SpawnPiece();
        }
    }
}
/* ------- Different type de blocs --------*/

void DrawBlock(int col, int row, Uint8 r, Uint8 g, Uint8 b) {
    SDL_Rect rect = { BOARD_X + col * CELL, row * CELL, CELL, CELL };
    SDL_SetRenderDrawColor(renderer, r, g, b, 255);
    SDL_RenderFillRect(renderer, &rect);
    SDL_SetRenderDrawColor(renderer, r / 2, g / 2, b / 2, 255);
    SDL_RenderDrawRect(renderer, &rect);
}

void DrawPiece(Point shape[4], int px, int py, Uint8 r, Uint8 g, Uint8 b) {
    for (int i = 0; i < 4; i++)
        DrawBlock(px + shape[i].x, py + shape[i].y, r, g, b);
}

/* ------- Texte centre dans un rectangle --------*/
void DrawTextCentered(const char *text, SDL_Rect box) {
    SDL_Color white = { 255, 255, 255, 255 };
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, text, white);
    if (!surf) return;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_Rect dst = { box.x + (box.w - surf->w) / 2,
                     box.y + (box.h - surf->h) / 2,
                     surf->w, surf->h };
    SDL_FreeSurface(surf);
    if (tex) {
        SDL_RenderCopy(renderer, tex, NULL, &dst);
        SDL_DestroyTexture(tex);
    }
}


/* ---------- 6. AFFICHAGE ---------- */
void Render(void) {
    /* 1) effacer l'ecran (fond noir) */
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);

    /* 2) ICI : dessiner la grille, la piece, le score... */

    /* contour du plateau */
    SDL_Rect board = { BOARD_X, 0, COLS * CELL, ROWS * CELL };
    SDL_SetRenderDrawColor(renderer, 80, 80, 80, 255);
    SDL_RenderDrawRect(renderer, &board);

    /* blocs deja poses */
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < COLS; c++)
            if (grid[r][c] != 0) {
                SDL_Color col = colors[grid[r][c]];
                DrawBlock(c, r, col.r, col.g, col.b);
            }

    switch (currentPiece) {
    case 1: DrawPiece(pieceI, px, py, 0, 255, 255); break;
    case 2: DrawPiece(pieceL, px, py, 255, 140,   0); break;
    case 3: DrawPiece(pieceJ, px, py,   0,  70, 255); break;
    case 4: DrawPiece(pieceS, px, py,   0, 220,   0); break;
    case 5: DrawPiece(pieceZ, px, py, 230,   0,   0); break;
    case 6: DrawPiece(pieceT, px, py, 200,   0, 200); break;
    case 7: DrawPiece(pieceO, px, py, 255, 215,   0); break;
    }

    if (state == STATE_GAMEOVER) {
        SDL_Rect replay = { BOARD_X + 20, 250, 260, 60 };
        SDL_Rect quit   = { BOARD_X + 20, 340, 260, 60 };
        SDL_SetRenderDrawColor(renderer, 0, menuChoice == 0 ? 200 : 80, 0, 255);
        SDL_RenderFillRect(renderer, &replay);
        SDL_SetRenderDrawColor(renderer, menuChoice == 1 ? 200 : 80, 0, 0, 255);
        SDL_RenderFillRect(renderer, &quit);
        SDL_Rect sel = (menuChoice == 0) ? replay : quit;
        SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
        SDL_RenderDrawRect(renderer, &sel);
        DrawTextCentered("Rejouer", replay);
        DrawTextCentered("Quitter", quit);
    }

    /* 3) afficher ce qui a ete dessine */
    SDL_RenderPresent(renderer);
}

/* ---------- 7. NETTOYAGE ---------- */
void Cleanup(void) {
    if (font)     TTF_CloseFont(font);
    TTF_Quit();
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window)   SDL_DestroyWindow(window);
    SDL_Quit();
}

/* ---------- 8. PROGRAMME PRINCIPAL ---------- */
int main(int argc, char *argv[]) {
    (void)argc; (void)argv;

    if (!Init()) {
        Cleanup();
        return 1;
    }

    Uint64 last = SDL_GetPerformanceCounter();

    /* La boucle de jeu : le schema qui se repete dans tous les jeux */
    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        double dt  = (double)(now - last) / SDL_GetPerformanceFrequency();
        last = now;

        HandleEvents();   /* 1. lire ce que fait le joueur  */
        Update(dt);       /* 2. faire evoluer le jeu         */
        Render();         /* 3. dessiner le resultat         */
    }

    Cleanup();
    return 0;
}
