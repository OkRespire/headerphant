/* potholez.c - a minesweeper-esque game where you
 * avoid falling into potholes. This game uses a
 * variety of the data structures and utilities
 * completed throughout the project. If you did them
 * correctly, this should compile to a functional game!
 *
 * NOTE: obviously the use of the utility headers in some
 * places is a little contrived. But hey, it's all in fun :)
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdbool.h>

#include <time.h>
#include <ctype.h>
#include <string.h>

#include "arena.h"
#include "fifo.h"
#include "filez.h"
#include "hashmap.h"
#include "stringz.h"
#include "vector.h"

#define GAME_SIDE 9
#define GAME_CELLS (GAME_SIDE * GAME_SIDE)
#define GAME_POTHOLES 10
#define GAME_SAFE (GAME_CELLS - GAME_POTHOLES)
#define GAME_NEIGHBORS 8
#define GAME_FIRST_COL 3U
#define GAME_ROW_BYTES (GAME_FIRST_COL + 2U * GAME_SIDE)
#define GAME_SAVE_PATH "potholez.sav"

#define GAME_ADD_SPRITE(map, key, glyph) \
	hashmap_insert((map), &(sprite_e){ (key) }, sizeof(sprite_e), (glyph), sizeof(char))

typedef enum {
	GAME_ERR_OK,
	GAME_ERR_ALLOC,
	GAME_ERR_IVARG,
	GAME_ERR_SAVE,
	GAME_ERR_LOAD,
} game_err_e;

typedef enum {
	GAME_EMPTY,
	// Keys 1 through 8 are the adjacent pothole counts.
	GAME_HIDDEN = GAME_NEIGHBORS + 1,
	GAME_FLAG,
	GAME_WRONG_FLAG,
	GAME_POTHOLE,
	GAME_FELL,
	GAME_SPRITE_COUNT,
} sprite_e;

typedef struct {
	int x, y;
} point_t;

typedef struct {
	sprite_e state[GAME_SIDE][GAME_SIDE];
	bool potholes[GAME_SIDE][GAME_SIDE];
	bool lost;

	int flags;
	int remaining;
} board_t;

typedef struct {
	const char *message;

	board_t board;
	string_t grid;

	bool quit;

	arena_t scratch;

	fifo_t pending;
	vector_t nearby;
	hashmap_t sprites;
} game_t;

void board_init(board_t *const board) {
	*board = (board_t){
		.remaining = GAME_SAFE
	};

	for (int y = 0; y < GAME_SIDE; y++) {
		for (int x = 0; x < GAME_SIDE; x++) {
			board->state[y][x] = GAME_HIDDEN;
		}
	}
}

bool game_init(game_t *const game) {
	*game = (game_t){
		.message = "your first move is safe :P",
	};
	board_init(&game->board);

	hashmap_pinit(&game->sprites, GAME_SPRITE_COUNT * 2U);
	if (game->sprites.err != HASHMAP_ERR_OK) {
		return false;
	}

	GAME_ADD_SPRITE(&game->sprites, GAME_EMPTY, ".");
	GAME_ADD_SPRITE(&game->sprites, GAME_HIDDEN, "#");
	GAME_ADD_SPRITE(&game->sprites, GAME_FLAG, "F");
	GAME_ADD_SPRITE(&game->sprites, GAME_WRONG_FLAG, "!");
	GAME_ADD_SPRITE(&game->sprites, GAME_POTHOLE, "*");
	GAME_ADD_SPRITE(&game->sprites, GAME_FELL, "X");

	GAME_ADD_SPRITE(&game->sprites, 1, "1");
	GAME_ADD_SPRITE(&game->sprites, 2, "2");
	GAME_ADD_SPRITE(&game->sprites, 3, "3");
	GAME_ADD_SPRITE(&game->sprites, 4, "4");
	GAME_ADD_SPRITE(&game->sprites, 5, "5");
	GAME_ADD_SPRITE(&game->sprites, 6, "6");
	GAME_ADD_SPRITE(&game->sprites, 7, "7");
	GAME_ADD_SPRITE(&game->sprites, 8, "8");

	if (game->sprites.len != GAME_SPRITE_COUNT) {
		return false;
	}

	arena_pinit(&game->scratch, GAME_CELLS * sizeof(point_t));
	fifo_pinit(&game->pending, sizeof(point_t), GAME_CELLS);
	vector_pinit(&game->nearby, sizeof(point_t), GAME_NEIGHBORS);

	if (game->scratch.err != ARENA_ERR_OK || game->pending.err != FIFO_ERR_OK ||
			game->nearby.err != VECTOR_ERR_OK || !string_pinit_len(&game->grid, (GAME_SIDE + 1U) * GAME_ROW_BYTES)) {
		return false;
	}

	memset(string_cstr(&game->grid), ' ', game->grid.len);
	for (size_t i = 0U; i < GAME_SIDE; i++) {
		string_set(&game->grid, (char)('A' + i), GAME_FIRST_COL + 2U * i);
		string_set(&game->grid, (char)('1' + i), (i + 1U) * GAME_ROW_BYTES);
		string_set(&game->grid, '\n', (i + 1U) * GAME_ROW_BYTES - 1U);
	}

	string_set(&game->grid, '\n', game->grid.len - 1U);
	return true;
}

void game_destroy(game_t *const game) {
	if (game == NULL) {
		return;
	}

	string_destroy(&game->grid, false);
	vector_destroy(&game->nearby, false);
	fifo_destroy(&game->pending, false);
	arena_destroy(&game->scratch, false);
	hashmap_destroy(&game->sprites, false);
}

sprite_e neighbors(game_t *const game, const point_t pos) {
	int count = 0;

	game->nearby.len = 0U;

	for (int y = pos.y - 1; y <= pos.y + 1; y++) {
		for (int x = pos.x - 1; x <= pos.x + 1; x++) {

			if (x < 0 || x >= GAME_SIDE ||
					y < 0 || y >= GAME_SIDE || (x == pos.x && y == pos.y)) {
				continue;
			}

			count += game->board.potholes[y][x];
			vector_push_back(&game->nearby, &(point_t){ .x = x, .y = y });
		}
	}
	return (sprite_e)count;
}

bool place_potholes(game_t *const game, const point_t first) {
	point_t *const candidates = (point_t *)arena_alloc(&game->scratch, GAME_CELLS * sizeof(point_t));
	int count = 0, pick;

	if (candidates == NULL) {
		return false;
	}
	for (int y = 0; y < GAME_SIDE; y++) {
		for (int x = 0; x < GAME_SIDE; x++) {
			if (abs(x - first.x) > 1 || abs(y - first.y) > 1) {
				candidates[count++] = (point_t){ .x = x, .y = y };
			}
		}
	}

	for (int i = 0; i < GAME_POTHOLES; i++) {
		pick = rand() % count;
		game->board.potholes[candidates[pick].y][candidates[pick].x] = true;
		candidates[pick] = candidates[--count];
	}

	arena_reset(&game->scratch);
	return true;
}

game_err_e save_game(const board_t *const board) {
	game_err_e err = GAME_ERR_SAVE;
	size_t i = 0U;

	filez_t file;
	string_t data;

	char tile;

	if (!string_pinit_len(&data, GAME_CELLS + GAME_SIDE)) {
		return GAME_ERR_ALLOC;
	}

	for (int y = 0; y < GAME_SIDE; y++) {
		for (int x = 0; x < GAME_SIDE; x++) {
			if (board->potholes[y][x]) {
				tile = board->state[y][x] == GAME_FLAG
					? 'M'
					: '*';
			} else if (board->state[y][x] == GAME_FLAG) {
				tile = 'F';
			} else {
				tile = board->state[y][x] == GAME_HIDDEN
					? '#'
					: '.';
			}

			string_set(&data, tile, i++);
		}

		string_set(&data, '\n', i++);
	}

	// Replace the previous save only after the full board has been flushed.
	filez_pinit(&file, GAME_SAVE_PATH ".tmp", "w");

	if (file.err == FILE_ERR_OK) {
		filez_write(&file, &data, true);

		if (file.err == FILE_ERR_OK && !ferror(file.fp)) {
			err = GAME_ERR_OK;
		}

	} else if (file.err == FILE_ERR_ALLOC) {
		err = GAME_ERR_ALLOC;
	}

	filez_destroy(&file, false);
	string_destroy(&data, false);

	if (err == GAME_ERR_OK && rename(GAME_SAVE_PATH ".tmp", GAME_SAVE_PATH) != 0) {
		return GAME_ERR_SAVE;
	}

	return err;
}

game_err_e load_game(game_t *const game) {
	game_err_e err = GAME_ERR_LOAD;

	char tile;
	filez_t file;

	board_t board;
	int potholes = 0;

	filez_pinit(&file, GAME_SAVE_PATH, "r");
	if (file.err != FILE_ERR_OK) {
		goto GAME_LOAD_TEARDOWN;
	}

	filez_rls(&file);
	if (file.err != FILE_ERR_OK || file.len != GAME_SIDE) {
		goto GAME_LOAD_TEARDOWN;
	}

	board_init(&board);
	for (int y = 0; y < GAME_SIDE; y++) {
		if (file.lines[y].len != GAME_SIDE + 1U || string_get(&file.lines[y], GAME_SIDE) != '\n') {
			goto GAME_LOAD_TEARDOWN;
		}

		for (int x = 0; x < GAME_SIDE; x++) {
			tile = string_get(&file.lines[y], (size_t)x);

			if (tile == '*' || tile == 'M') {
				board.potholes[y][x] = true;
				potholes++;
			} else if (tile == '.') {
				board.state[y][x] = GAME_EMPTY;
				board.remaining--;
			} else if (tile != '#' && tile != 'F') {
				goto GAME_LOAD_TEARDOWN;
			}

			if (tile == 'F' || tile == 'M') {
				board.state[y][x] = GAME_FLAG;
				board.flags++;
			}
		}
	}

	if (board.remaining <= 0 || potholes != (board.remaining == GAME_SAFE
		? 0
		: GAME_POTHOLES)) {
		goto GAME_LOAD_TEARDOWN;
	}

	game->board = board;
	for (int y = 0; y < GAME_SIDE; y++) {
		for (int x = 0; x < GAME_SIDE; x++) {
			if (board.state[y][x] == GAME_EMPTY) {
				game->board.state[y][x] = neighbors(game, (point_t){ .x = x, .y = y });
			}
		}
	}
	err = GAME_ERR_OK;

GAME_LOAD_TEARDOWN:
	if (file.err == FILE_ERR_ALLOC) {
		err = GAME_ERR_ALLOC;
	}
	filez_destroy(&file, false);
	return err;
}

bool game_reveal(game_t *const game, const point_t pos) {
	point_t current;
	const point_t *next;

	if (game->board.remaining == GAME_SAFE && !place_potholes(game, pos)) {
		return false;
	}

	if (game->board.potholes[pos.y][pos.x]) {
		game->board.lost = true;
		game->board.state[pos.y][pos.x] = GAME_FELL;
	} else {
		fifo_push(&game->pending, &pos);
	}

	while (game->pending.len > 0U) {
		fifo_pop(&game->pending, &current);

		game->board.state[current.y][current.x] = neighbors(game, current);
		game->board.remaining--;

		if (game->board.state[current.y][current.x] != GAME_EMPTY) {
			continue;
		}

		for (size_t i = 0U; i < game->nearby.len; i++) {
			next = (const point_t *)vector_get(&game->nearby, i);
			if (game->board.state[next->y][next->x] != GAME_HIDDEN) {
				continue;
			}

			// Mark on push so overlapping empty regions queue each cell only once.
			game->board.state[next->y][next->x] = GAME_EMPTY;
			fifo_push(&game->pending, next);
		}
	}

	if (!game->board.lost && game->board.remaining > 0) {
		return true;
	}

	game->message = game->board.lost
		? "it's over... X: fell into a pothole   *: pothole   !: wrong flag"
		: "you're winner!";

	for (int y = 0; y < GAME_SIDE; y++) {
		for (int x = 0; x < GAME_SIDE; x++) {

			if (game->board.potholes[y][x] && game->board.state[y][x] != GAME_FELL) {
				game->board.state[y][x] = GAME_POTHOLE;
			} else if (game->board.state[y][x] == GAME_FLAG) {
				game->board.state[y][x] = GAME_WRONG_FLAG;
			}
		}
	}
	return true;
}

void game_render(game_t *const game) {
	size_t row;

	const bool finished = game->board.lost ||
		game->board.remaining == 0;

	const hashitem_t *sprite;

	for (size_t y = 0U; y < GAME_SIDE; y++) {
		row = (y + 1U) * GAME_ROW_BYTES + GAME_FIRST_COL;

		for (size_t x = 0U; x < GAME_SIDE; x++) {
			sprite = hashmap_get(&game->sprites, &game->board.state[y][x], sizeof(sprite_e));
			string_set(&game->grid, sprite == NULL
				? '?'
				: *(const char *)sprite->data, row + 2U * x);
		}
	}

	if (isatty(STDOUT_FILENO)) {
		printf("\x1b[2J\x1b[H");
	}

	printf("potholez   potholes: %d   flags: %d   safe tiles left: %d\n\n",
		GAME_POTHOLES, game->board.flags, game->board.remaining);
	printf("%s\n", string_cstr(&game->grid));
	printf("%s\n", game->message);

	if (!finished) {
		printf("<coord>: open   M <coord>: toggle mark   S: save   ");
	}

	printf("L: load   R: restart   Q: quit\n> ");
	fflush(stdout);
}

game_err_e game_action(game_t *const game, const int action) {
	game_err_e err;

	switch (action) {
		case 'Q':
			game->quit = true;
			return GAME_ERR_OK;

		case 'R':
			board_init(&game->board);
			game->message = "New board. Your first move is safe.";
			return GAME_ERR_OK;

		case 'L':
			err = load_game(game);
			game->message = err == GAME_ERR_OK
				? "Game loaded."
				: "Save missing or invalid.";
			return err;

		case 'S':
			if (game->board.lost || game->board.remaining == 0) {
				return GAME_ERR_IVARG;
			}

			err = save_game(&game->board);
			game->message = err == GAME_ERR_OK
				? "Saved to " GAME_SAVE_PATH "."
				: "Could not save the game.";

			return err;

		default:
			game->message = "Unknown action.";
			return GAME_ERR_IVARG;
	}
}

game_err_e game_command(game_t *const game, string_t *const args, const size_t count) {
	size_t coord = 0U;
	int action, x, y;

	if (args[0].len == 1U) {
		action = toupper((unsigned char)string_get(&args[0], 0U));

		if (action != 'M') {
			return game_action(game, action);
		}

		if (count == 1U) {
			game->message = "Usage: M <coord>";
			return GAME_ERR_IVARG;
		}

		coord = 1U;
	}

	if (game->board.lost || game->board.remaining == 0) {
		return GAME_ERR_IVARG;
	}

	x = toupper((unsigned char)string_get(&args[coord], 0U)) - 'A';
	y = string_get(&args[coord], 1U) - '1';

	if (x < 0 || x >= GAME_SIDE || y < 0 || y >= GAME_SIDE) {
		game->message = "Coordinate outside the board.";
		return GAME_ERR_IVARG;
	}

	if (game->board.state[y][x] <= GAME_NEIGHBORS) {
		game->message = "That tile is already open.";
		return GAME_ERR_IVARG;
	}

	game->message = "#: hidden   .: empty   F: flag   Numbers count nearby potholes.";

	if (coord == 1U) {
		game->board.state[y][x] = game->board.state[y][x] == GAME_FLAG
			? GAME_HIDDEN
			: GAME_FLAG;

		game->board.flags += game->board.state[y][x] == GAME_FLAG
			? 1
			: -1;

		return GAME_ERR_OK;
	}

	if (game->board.state[y][x] == GAME_FLAG) {
		game->message = "Remove the flag before opening that tile.";
		return GAME_ERR_IVARG;
	}

	return game_reveal(game, (point_t){
			.x = x,
			.y = y })
		? GAME_ERR_OK
		: GAME_ERR_ALLOC;
}

int main(void) {
	int status = EXIT_FAILURE;
	size_t count;
	ssize_t len;

	game_t game;
	game_err_e err;

	string_t input = {0};
	string_t endings = {0};
	string_t *args;

	srand((unsigned)time(NULL));

	if (!game_init(&game)) {
		fprintf(stderr, "MAIN: Could not initialize the board.\n");
		goto GAME_MAIN_TEARDOWN;
	}

	string_pinit(&endings, "\r\n");
	if (endings.err != STRING_ERR_OK) {
		fprintf(stderr, "MAIN: Could not initialize line endings.\n");
		goto GAME_MAIN_TEARDOWN;
	}

	while (!game.quit) {
		game_render(&game);

		len = getline(&input.backer, &input.n, stdin);
		if (len < 0) {
			break;
		}

		input.len = (size_t)len;
		input.len = string_cspn(&input, &endings);
		input.backer[input.len] = '\0';

		if (input.len == 0U) {
			continue;
		}

		args = string_ctoken(&input, ' ', 0U, &count);
		if (args == NULL) {
			fprintf(stderr, "MAIN: Could not split the command.\n");
			goto GAME_MAIN_TEARDOWN;
		}

		err = game_command(&game, args, count);
		string_fields_destroy(args, count, true);

		if (err == GAME_ERR_ALLOC) {
			fprintf(stderr, "MAIN: Could not allocate memory for the command.\n");
			goto GAME_MAIN_TEARDOWN;
		}
	}

	status = EXIT_SUCCESS;

GAME_MAIN_TEARDOWN:
	string_destroy(&endings, false);
	string_destroy(&input, false);
	game_destroy(&game);
	return status;
}
