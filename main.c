#include <stdio.h>
#include <stdlib.h>     //"cls"
#include <ctype.h>      //toupper()
#include <windows.h>    //Sleep()
#include <stdbool.h>    //special missile

#define BOARDSIZE 10
#define MAX_NAME_LEN 30
#define MAX_MOVES 200                       //200 because each board is 100 cells large, so 200 is the absolute limit

#define SAVE_FILE       "Saved_Game.sav"    //using .sav because its more commonly used for games
#define FINISHED_FILE   "Finished_Game.sav" //.bin or .dat also work and are more 'honest' about where they are


#define C_RESET   "\033[0m"
#define C_BORDER  "\033[36m"     // cyan for the grid border (cells and outer frame)
#define C_LABEL   "\033[37m"     // white for row/column labels
#define C_WATER   "\033[34m"     // blue for empty cells
#define C_SHIP    "\033[33m"     // yellow for your own ships
#define C_HIT     "\033[1;92m"   // green for hits   (1; adds bold)
#define C_MISS    "\033[1;31m"   // red for misses   (1; adds bold)




//an enum for the grouped set of constants rather then using #define over and over
typedef enum{   EMPTY = 0,
                DESTROYER = 1,
                SUBMARINE = 2,
                CRUISER = 3,
                BATTLESHIP = 4,
                CARRIER = 5 
            } ShipType;

typedef enum{   MISS = 8,
                HIT = 9
            } ShotResult;





typedef struct{
    int turnNumber;
    char playerName[MAX_NAME_LEN];
    int row;
    int col;
    ShotResult result;
} Move;

//struct to get the information for each indivdual player from the game state struct (a and b)
typedef struct{
    char name[MAX_NAME_LEN];
    int ships[BOARDSIZE][BOARDSIZE];
    int guesses[BOARDSIZE][BOARDSIZE];
    bool missileUsed;
} Player;

//game state struct that holds the current games information
typedef struct{
    Player a;
    Player b;
    int turnCounter;
    Move moves[MAX_MOVES];
    int moveCount;
} GameState;



//board operations
void initialise_board(int board[BOARDSIZE][BOARDSIZE]);
void display_board(const int board[BOARDSIZE][BOARDSIZE]);

// input
void read_coordinates(int *row, int *col);

// game logic
const char *ship_name(ShipType s);
ShotResult fire_shot(Player *attacker, Player *defender, int row, int col, bool useMissile);  
int  is_sunk(const Player *p, ShipType ship);
int  is_game_over(const Player *p);

//special misile
bool ask_missile_choice(const Player *attacker);    
void sink_whole_ship(Player *attacker, Player *defender, ShipType ship);

// ship placement
void place_ships(Player *p);
int  try_place_ships(Player *p, ShipType type, int size, int row, int col, char orientation);

// move history
void add_move(GameState *game, const char *playerName, int row, int col, ShotResult result);

// menus and flow
int  start_menu(void);
int  game_menu(GameState *game);
void setup_new_game(GameState *game);
void clear_screen(void);
void transition_players(void);
int take_turn(GameState *game, Player *attacker, Player *defender);

// save / load
void save_game(const GameState *game);
int  load_game(GameState *game);
void save_finished_game(const GameState *game);
int  load_finished_game(GameState *game);
void replay_finished_game(void);




//main
int main(void){

    GameState game;


    //calling start menu
    switch(start_menu()){
        case 1:
            setup_new_game(&game);
            break;

        case 2:
            if(load_game(&game) == 0){
                printf( C_SHIP "No game could be found to load.\n" C_RESET);
                return 0;
            }
            break;

        case 3:
            replay_finished_game();
            return 0;
    }



    //while game loop so it can only end if user chooses to or either player A or B wins
    while(1){
        printf("\n\nTURN %d\n\n", game.turnCounter);

        //player A fires at player B
        if(take_turn(&game, &game.a, &game.b) == 1){   //take_turn returns 1 if the defender is fully sunk
            break;
        }

        transition_players();

        //player B fires at player A
        if(take_turn(&game, &game.b, &game.a) == 1){
            break;
        }

        game.turnCounter++;

        //between-turn menu (save | load | exit)
        if(game_menu(&game) == 0){      //returns 0 if the user chose to exit
            return 0;
        }
    }

    return 0;
}





//functions

void display_board(const int board[BOARDSIZE][BOARDSIZE]){

    //--- column header (white numbers) ---
    printf("\n   ");
    for(int col = 0; col < BOARDSIZE; col++){
        printf(C_LABEL "%4d  " C_RESET, col + 1);    
    }
    printf("\n");

    for(int row = 0; row < BOARDSIZE; row++){

        //--- horizontal border line above this row (cyan) ---
        printf("   " C_BORDER);
        for(int col = 0; col < BOARDSIZE; col++){
            printf("+-----");
        }
        printf("+" C_RESET "\n");

        //--- row label (white) then the row of cells ---
        printf(C_LABEL " %c " C_RESET, 'A' + row);

        for(int col = 0; col < BOARDSIZE; col++){

            printf(C_BORDER "|" C_RESET);

            switch(board[row][col]){                  
                case EMPTY:      printf(C_WATER "  .  " C_RESET); break;
                case DESTROYER:  printf(C_SHIP  "  D  " C_RESET); break;
                case SUBMARINE:  printf(C_SHIP  "  S  " C_RESET); break;
                case CRUISER:    printf(C_SHIP  "  R  " C_RESET); break;
                case BATTLESHIP: printf(C_SHIP  "  B  " C_RESET); break;
                case CARRIER:    printf(C_SHIP  "  C  " C_RESET); break;
                case MISS:       printf(C_MISS  "  O  " C_RESET); break;
                case HIT:        printf(C_HIT   "  X  " C_RESET); break;
            }
        }

        printf(C_BORDER "|" C_RESET "\n");
    }

    //--- bottom border of the whole board (cyan) ---
    printf("   " C_BORDER);
    for(int col = 0; col < BOARDSIZE; col++){
        printf("+-----");
    }
    printf("+" C_RESET "\n");
}





void initialise_board(int board[BOARDSIZE][BOARDSIZE]){

    for(int row = 0; row < BOARDSIZE; row++){
        for(int col = 0; col < BOARDSIZE; col++){
            board[row][col] = EMPTY;
        }
    }
}




void read_coordinates(int *row,int *col){

    char input[20];
    char rowChar;
    int colNum;
    int valid = 0;

    char maxRow = 'A' + BOARDSIZE - 1;  //largest row letter

    while(valid == 0){

        printf("Please enter coordinates (e.g. A5): ");

        //reads entire line so nothing is left in input buffer
        if(fgets(input, sizeof(input), stdin) == NULL){
            continue;
        }

        if(sscanf(input, " %c %d", &rowChar,  &colNum) == 2){

            rowChar = toupper(rowChar); //now can use both 'a' and 'A'

            //check that both the row letter and column number sit inside the board's range
            if(rowChar >= 'A' && rowChar <= maxRow && colNum >= 1 && colNum <= BOARDSIZE){

                *row = rowChar - 'A';
                *col = colNum - 1;
                valid = 1;
            }
            else{
                printf( C_MISS "Out of range. Use A-%c and 1-%d.\n" C_RESET, maxRow, BOARDSIZE);
            }
        }
        else{
            printf( C_MISS "Invalid format. Try again (e.g. C9).\n" C_RESET);
        }
    }
}





void sink_whole_ship(Player *attacker, Player *defender, ShipType ship){

    for(int row = 0; row < BOARDSIZE; row++){
        for(int col = 0; col < BOARDSIZE; col++){

            //destroy cell on defender board and light up attackers guess board
            if(defender -> ships[row][col] == ship){
                defender -> ships[row][col] = HIT;
                attacker -> guesses[row][col] = HIT;
            }
        }
    }
}






ShotResult fire_shot(Player *attacker, Player *defender, int row, int col, bool useMissile){

    //storing what was there before cell is overrided
    ShipType shipHit = defender -> ships[row][col];


    //--- miss (empty water) ---
    if(shipHit == EMPTY){
        printf("\n" C_MISS "Miss!" C_RESET "\n");
        attacker->guesses[row][col] = MISS;
        return MISS;
    }

    //--- hit ---

    //missile destroys the entire ship in one shot, no matter how big it is
    if(useMissile == true){
        sink_whole_ship(attacker, defender, shipHit);
        printf("\n" C_HIT "DIRECT MISSILE HIT!" C_RESET " The entire %s was destroyed!\n", ship_name(shipHit));
        return HIT;
    }

    //normal shot   |   mark the single cell on both boards
    printf("\n" C_HIT "Hit!" C_RESET "\n");
    attacker->guesses[row][col] = HIT;
    defender->ships[row][col]   = HIT;

    //check if that hit finished off the ship
    if(is_sunk(defender, shipHit) == 1){
        printf("You sunk the %s!\n", ship_name(shipHit));
    }

    return HIT;
}





int is_sunk(const Player *p, ShipType ship){


    //scan the whole board for any survivng cell of this ship
    for(int row = 0; row < BOARDSIZE; row++){
        for(int col = 0; col < BOARDSIZE; col++){


            //found an unhit part   |   ship is not sunk yet
            if(p -> ships[row][col] == ship){
                return 0;
            }
        }
    }

    //no surviving parts found  |   every cell was hit, ship is sunk
    return 1;
}




int is_game_over(const Player *p){


    //scan every cell   |   if any ship type is still on the board,the game continues
    for(int row = 0; row < BOARDSIZE; row++){
        for(int col = 0; col < BOARDSIZE; col++){

            
            if( p->ships[row][col] == DESTROYER     ||
                p->ships[row][col] == SUBMARINE     ||
                p->ships[row][col] == CRUISER       ||
                p->ships[row][col] == BATTLESHIP    ||
                p->ships[row][col] == CARRIER       ){

                return 0;
            }
        }
    }

    //no ship cells found   |   all ships sunk, game is now over
    return 1;
}





int try_place_ships(Player *p, ShipType type, int size, int row, int col, char orientation){

    //orientation must be H or V
    if(orientation != 'H' && orientation != 'V'){
        return 0;
    }

    //step direction: horizontal advances columns, vertical advances rows
    int dRow = (orientation == 'V') ? 1 : 0;
    int dCol = (orientation == 'H') ? 1 : 0;

    //work out the last cell the ship would occupy and reject if it runs off the board
    int endRow = row + (size - 1) * dRow;
    int endCol = col + (size - 1) * dCol;

    if(endRow >= BOARDSIZE || endCol >= BOARDSIZE){
        return 0;
    }

    //first pass — confirm every cell the ship needs is empty
    for(int i = 0; i < size; i++){
        int r = row + i * dRow;
        int c = col + i * dCol;

        if(p->ships[r][c] != EMPTY){
            return 0;
        }
    }

    //second pass — only now do we actually place the ship
    for(int i = 0; i < size; i++){
        int r = row + i * dRow;
        int c = col + i * dCol;

        p->ships[r][c] = type;
    }

    return 1;
}






//maps a ship type to its display name (used by fire_shot and anywhere a name is needed)
const char *ship_name(ShipType s){
    switch(s){
        case DESTROYER:  return "Destroyer";
        case SUBMARINE:  return "Submarine";
        case CRUISER:    return "Cruiser";
        case BATTLESHIP: return "Battleship";
        case CARRIER:    return "Carrier";
        default:         return "Unknown ship";
    }
}






void place_ships(Player *p){

    int shipType[] = {CARRIER, BATTLESHIP, CRUISER, SUBMARINE, DESTROYER};

    int shipSize[] = {5, 4, 3, 3, 2};

    char *shipNames[] = {"Carrier", "Battleship", "Cruiser", "Submarine", "Destroyer"};

    printf("\n%s, place your ships!\n", p->name);

    //ship loop
    for(int i = 0; i < 5; i++){

        int placed = 0;

        while(placed == 0){

            printf("\nPlacing %s, size %d\n", shipNames[i], shipSize[i]);

            printf("\nYour board so far:\n");
            display_board(p->ships);

            int row = 0;
            int col = 0;
            read_coordinates(&row, &col);

            char orientation = ' ';
            int validOrientation = 0;

            while(validOrientation == 0){

                printf("How would you like to place your ship? ('H' for horizontal, 'V' for vertical): ");
                scanf(" %c", &orientation);
                getchar();
                orientation = toupper(orientation);   //accept 'h'/'v' as well as 'H'/'V'

                if(orientation == 'H' || orientation == 'V'){
                    validOrientation = 1;
                }
                else{
                    printf( C_MISS "\nInvalid orientation. Only H or V!\n" C_RESET);
                }
            }

            // try to place the current ship
            placed = try_place_ships(p, shipType[i], shipSize[i], row, col, orientation);

            // show error if placement failed
            if(placed == 0){
                printf( C_MISS "\nInvalid placement! Ship cannot overlap or go outside board. Try again!\n" C_RESET );
            }
        }
    }

    // final board after all ships are placed
    printf("\n\nAll ships are placed!\n");
    display_board(p->ships);


    for(int countDown = 3; countDown >= 1; countDown--){    //decided to go with a count down so the user knows how long they have to go over their board quickly

        printf("game will continue in: %d\n", countDown);
        Sleep(1000);       //using sleep so it shows the user their complete board for a little before clearing the screen and starting the game
    }

    clear_screen();
}






//runs one player's turn   |   returns 1 if the defender has lost (game over)
int take_turn(GameState *game, Player *attacker, Player *defender){

    int row = 0;
    int col = 0;
    bool useMissile = false;

    printf("\nIts %s's turn!\n", attacker->name);

    //does player still have missile to use?
    if(attacker -> missileUsed == false){
        printf(C_HIT "You still have your SPECIAL MISSILE available!" C_RESET "\n");
    }

    printf("\nYour ships:\n");
    display_board(attacker->ships);

    printf("\nYour guesses so far:\n");
    display_board(attacker->guesses);

    //ask if they want to fire the missile
    useMissile = ask_missile_choice(attacker);


    //dont let them fire at a cell they already shot at
    while(1){

        printf("\nEnter the coordinates you wish to fire at %s's board.\n", defender->name);
        read_coordinates(&row, &col);

        if(attacker->guesses[row][col] == HIT || attacker->guesses[row][col] == MISS){
            printf( C_MISS "\nYou have already fired there. Try a different coordinate.\n" C_RESET );
            continue;
        }

        break;
    }

    //record result of players shot
    ShotResult result = fire_shot(attacker, defender, row, col, useMissile);

    //the missile is one-time use so make sure the missileUsed is now true
    if(useMissile == true){
        attacker->missileUsed = true;
    }

    //record the shot in the move history
    add_move(game, attacker->name, row, col, result);

    //if the defender has no ships left, the attacker wins
    if(is_game_over(defender) == 1){
        printf( C_HIT "\n%s wins! All of %s's ships have been sunk!\n" C_RESET, attacker->name, defender->name);
        save_finished_game(game);
        return 1;
    }

    return 0;
}




//is player using missile function  |   have they used it?  |   returns true if they havent used missile
bool ask_missile_choice(const Player *attacker){

    char choice = ' ';

    while(1){

        printf( C_HIT "\nUse your SPECIAL MISSILE this turn? (Y/N): " C_RESET );
        scanf(" %c", &choice);
        getchar();
        choice = toupper(choice);

        if(choice == 'Y'){

            //if they have used missile we will make them choose only normal shot
            if(attacker -> missileUsed == true){
                printf( C_MISS "\nYou no longer can use your SPECIAL MISSILE.\n" C_RESET );
            }
            else{
                return true;
            }
        }
        else if(choice == 'N'){
            return false;
        }
        else{
            printf( C_MISS "\nPlease enter Y or N.\n" C_RESET );
        }
    }
}



//start menu
int start_menu(void){

    int choice = 0;

    printf( C_HIT "\n\n    ***BATTLE SHIPS***\n\n" C_RESET );


    printf( C_MISS "\n\nTIP:  " C_RESET "when you place a ship (e.g. D6)\n      then go to chose Horizontal or Vertical (displayed in game as 'H' and 'V')\n");
    printf("      If V (vertical) The ship will display *DOWN* from your choice (e.g. D6, E6, ...etc)\n");
    printf("      OR if H (horizontal) The ship will display *RIGHT* from your choice (e.g. D6, D7, ...etc)\n\n\n");

    printf( C_MISS "SPECIAL MISSILE:  " C_RESET "each player gets only *ONE* special missile that can destroy any ship with one hit\n\n\n");

    //while choice is less 1 or greater than 3
    do {

        printf( C_SHIP "\nWould you like to...\n" C_RESET );

        printf("\n1. Start New Game.\n");
        printf("2. Load Saved Game.\n");
        printf("3. Replay Completed Game.\n");

        printf(C_SHIP "\nEnter Choice (1-3): " C_RESET );
        scanf("%d", &choice);
        getchar();

        if(choice < 1 || choice > 3){
            clear_screen();
            printf("\nPretty confident %d was NOT a choice to pick from, READ IT and try again." C_HIT "\n\n    ***BATTLE SHIPS***\n\n" C_RESET, choice);
        }

    } while(choice < 1 || choice > 3);

    return choice;
}






//saving game
void save_game(const GameState *game){

    FILE *save = fopen(SAVE_FILE, "wb");

    if(save == NULL){
        perror( C_MISS "\nCould not save game.\n" C_RESET );
        return;
    }

    //starts from game struct, reads its size, how many files and which file to write to
    if(fwrite(game, sizeof(GameState), 1, save) != 1){

        printf( C_MISS "\nError saving game.\n" C_RESET );

        fclose(save);

        return;
    }

    fclose(save);

    printf( C_HIT "\nGame Successfully Saved" C_RESET);
}






//loading game
int load_game(GameState *game){

    FILE *load = fopen(SAVE_FILE, "rb");

    if(load == NULL){
        perror( C_MISS "\nNo Save File Was Found.\n" C_RESET );
        return 0;
    }

    if(fread(game, sizeof(GameState), 1, load) != 1){

        printf( C_MISS "\nError loading game.\n" C_RESET );

        fclose(load);

        return 0;
    }

    fclose(load);

    printf( C_HIT "\nGame Successfully Loaded" C_RESET );
    return 1;
}






//bringing in names and board after game menu sectiion in main
void setup_new_game(GameState *game){

    game->turnCounter = 1;

    //making sure every new game starts with an empty move history
    game->moveCount = 0;

    initialise_board(game->a.ships);
    initialise_board(game->a.guesses);
    initialise_board(game->b.ships);
    initialise_board(game->b.guesses);

    //both players start with missile available
    game -> a.missileUsed = false;
    game -> b.missileUsed = false;

    printf("\nPlayer A, Enter your name!: ");
    fgets(game->a.name, MAX_NAME_LEN, stdin);
    sscanf(game->a.name, "%29s", game->a.name);

    printf("Player B, Enter your name!: ");
    fgets(game->b.name, MAX_NAME_LEN, stdin);
    sscanf(game->b.name, "%29s", game->b.name);

    place_ships(&game->a);

    //switch players
    transition_players();

    place_ships(&game->b);

    printf("\nPress Enter to start the game...");
    getchar();
}





//clears screen inbetween turns to avoid cheating and make game look alot smoother
void clear_screen(void){
    system("cls");
}


//avoids rewriting the same getchar() so often
void transition_players(void){

    printf("\nPress Enter and pass to next player...");
    getchar();

    clear_screen();

    printf("\nWhen next player is ready, press Enter...");
    getchar();
}






//game menu between turns
int game_menu(GameState *game){

    int choice = 0;

    do {
        printf( C_WATER "\n\n--- GAME MENU ---\n" C_RESET );
        printf("1. Continue game\n");
        printf("2. Save game\n");
        printf("3. Load saved game\n");
        printf("4. Start new game\n");
        printf("5. Exit game\n");

        printf("\nEnter choice: ");
        scanf("%d", &choice);
        getchar();

        if(choice < 1 || choice > 5){
            printf( C_MISS "\nInvalid choice. Try again.\n" C_RESET );
        }

    } while(choice < 1 || choice > 5);

    if(choice == 1){
        transition_players();
        return 1;
    }

    if(choice == 2){
        save_game(game);
        transition_players();
        return 1;
    }

    if(choice == 3){

        if(load_game(game) == 0){
            printf( C_MISS "\nCould not load game. Continuing current game.\n" C_RESET );
        }

        transition_players();
        return 1;
    }

    if(choice == 4){
        printf("\nStarting a new game...\n");
        setup_new_game(game);
        return 1;
    }

    if(choice == 5){
        printf("\nExiting game...\n");
        return 0;
    }

    return 1;
}






void add_move(GameState *game, const char *playerName, int row, int col, ShotResult result){

    //check move limit
    if(game->moveCount >= MAX_MOVES){
        printf("\nMove history is full.\n");
        return;
    }

    //store turn
    game->moves[game->moveCount].turnNumber = game->turnCounter;

    //copy player name safely
    //copying the players name into the string with a limit of MAX_NAME_LEN characters
    snprintf(game->moves[game->moveCount].playerName, MAX_NAME_LEN, "%s", playerName);

    //store shot location
    game->moves[game->moveCount].row = row;
    game->moves[game->moveCount].col = col;

    //store hit or miss
    game->moves[game->moveCount].result = result;

    //move to next slot
    game->moveCount++;
}






//saving completed game
void save_finished_game(const GameState *game){

    FILE *finished = fopen(FINISHED_FILE, "wb");

    if(finished == NULL){
        perror( C_MISS "\nCould not save completed game.\n" C_RESET );
        return;
    }

    //write completed game state
    if(fwrite(game, sizeof(GameState), 1, finished) != 1){

        printf( C_MISS "\nError saving completed game.\n" C_RESET );

        fclose(finished);

        return;
    }

    fclose(finished);

    printf( C_HIT "\nCompleted game saved.\n" C_RESET );
}






//loading completed game
int load_finished_game(GameState *game){

    FILE *finished = fopen(FINISHED_FILE, "rb");

    if(finished == NULL){
        perror( C_MISS "\nNo completed game was found.\n" C_RESET );
        return 0;
    }

    //read completed game state
    if(fread(game, sizeof(GameState), 1, finished) != 1){

        printf( C_MISS "\nError loading completed game.\n" C_RESET );

        fclose(finished);

        return 0;
    }

    fclose(finished);

    return 1;
}






//replay completed game
void replay_finished_game(void){

    GameState game;

    if(load_finished_game(&game) == 0){
        return;
    }

    printf( C_HIT "\n\n--- REPLAY COMPLETED GAME ---\n" C_RESET );

    printf("\nPlayer A: %s", game.a.name);
    printf("\nPlayer B: %s", game.b.name);

    printf("\n\nTotal moves: %d\n", game.moveCount);

    for(int i = 0; i < game.moveCount; i++){

        //converts the columns values back to letters so display is C5 instead of 24
        char rowChar = 'A' + game.moves[i].row;
        int colNum = game.moves[i].col + 1;

        printf("\nTurn %d\n", game.moves[i].turnNumber);
        printf("%s fired at %c%d: ",
            game.moves[i].playerName,
            rowChar,
            colNum
        );

        if(game.moves[i].result == HIT){
            printf( C_HIT "Hit\n" C_RESET );
        }
        else if(game.moves[i].result == MISS){
            printf( C_MISS "Miss\n" C_RESET );
        }
        else{
            printf( C_SHIP "Unknown result\n" C_RESET );
        }

        printf("Press Enter for next move...");
        getchar();
    }

    printf( C_BORDER "\nReplay finished.\n" C_RESET );
}