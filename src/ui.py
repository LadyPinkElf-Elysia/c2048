import os
import sys
import tomllib
import pygame
from pathlib import Path
from c2048 import Direction
from game import Game


HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
for path in (HERE, ROOT):
    if str(path) not in sys.path:
        sys.path.insert(0, str(path))


WINDOW_WIDTH = 560
MARGIN = 24
GAP = 12
HEADER_HEIGHT = 132

DIRECTION_KEYS = {
    pygame.K_UP: Direction.UP,
    pygame.K_DOWN: Direction.DOWN,
    pygame.K_LEFT: Direction.LEFT,
    pygame.K_RIGHT: Direction.RIGHT,
}

# pygame 2.6.1's SysFont fails when a Windows font registry key contains a
# non-string value (for example, an application's timestamp entry).
FALLBACK_FONTS = {
    "microsoftyahei": ("msyh.ttc", "msyhbd.ttc"),
    "microsoftyaheiui": ("msyh.ttc", "msyhbd.ttc"),
}


def load_font(name: str, size: int, *, bold: bool = False) -> pygame.font.Font:
    try:
        return pygame.font.SysFont(name, size, bold=bold)
    except TypeError:
        simple_name = "".join(char.lower() for char in name if char.isalnum())
        files = FALLBACK_FONTS.get(simple_name)
        if files is not None:
            fonts_dir = Path(os.environ.get("WINDIR", r"C:\Windows")) / "Fonts"
            for filename in files[1 if bold else 0:]:
                font_path = fonts_dir / filename
                if font_path.is_file():
                    return pygame.font.Font(str(font_path), size)

        font = pygame.font.Font(None, size)
        font.set_bold(bold)
        return font


def load_config() -> dict:
    with (HERE / "ui.toml").open("rb") as file:
        config = tomllib.load(file)

    for name, value in config["colors"].items():
        config["colors"][name] = pygame.Color(*value)
    for name, value in config["tilecolors"].items():
        config["tilecolors"][name] = pygame.Color(*value)

    return config


def draw(screen: pygame.Surface, game: Game, config: dict, fonts) -> None:
    text = config["text"]
    colors = config["colors"]
    tilecolors = config["tilecolors"]
    title_font, label_font, score_font, tile_font = fonts

    board_width = WINDOW_WIDTH - 2 * MARGIN
    cell_size = (board_width - GAP * (game.cols + 1)) // game.cols
    board_height = GAP * (game.rows + 1) + cell_size * game.rows

    screen.fill(colors["background"])

    title = title_font.render(text["title"], True, colors["text"])
    screen.blit(title, (MARGIN, 20))

    target = label_font.render(f'{text["target"]}：{game.target}', True, colors["text"])
    screen.blit(target, (MARGIN, 100))

    score = score_font.render(f'{text["score"]}：{game.score}', True, colors["text"])
    score_rect = score.get_rect(topright=(WINDOW_WIDTH - MARGIN, 36))
    screen.blit(score, score_rect)

    board_rect = pygame.Rect(MARGIN, HEADER_HEIGHT, board_width, board_height)
    pygame.draw.rect(screen, colors["board"], board_rect, border_radius=12)

    for r in range(game.rows):
        for c in range(game.cols):
            x = MARGIN + GAP + c * (cell_size + GAP)
            y = HEADER_HEIGHT + GAP + r * (cell_size + GAP)
            cell_rect = pygame.Rect(x, y, cell_size, cell_size)
            value = game[r, c]

            if value == 0:
                color = colors["empty"]
            else:
                color = tilecolors.get(str(value), colors["darktile"])
            pygame.draw.rect(screen, color, cell_rect, border_radius=8)

            if value != 0:
                if value <= 4:
                    text_color = colors["text"]
                else:
                    text_color = colors["lighttext"]
                value_text = tile_font.render(str(value), True, text_color)
                value_rect = value_text.get_rect(center=cell_rect.center)
                screen.blit(value_text, value_rect)


def main() -> None:
    pygame.init()
    config = load_config()
    game = Game()

    board_width = WINDOW_WIDTH - 2 * MARGIN
    cell_size = (board_width - GAP * (game.cols + 1)) // game.cols
    board_height = GAP * (game.rows + 1) + cell_size * game.rows
    window_height = HEADER_HEIGHT + board_height + MARGIN

    screen = pygame.display.set_mode((WINDOW_WIDTH, window_height))
    pygame.display.set_caption(config["text"]["title"])
    clock = pygame.time.Clock()

    font_name = config["font"]["name"]
    fonts = (
        load_font(font_name, 72, bold=True),
        load_font(font_name, 18, bold=True),
        load_font(font_name, 36, bold=True),
        load_font(font_name, 44, bold=True),
    )

    running = True
    while running:
        for event in pygame.event.get():
            if event.type == pygame.QUIT:
                running = False
            elif event.type == pygame.KEYDOWN:
                direction = DIRECTION_KEYS.get(event.key)
                if direction is not None:
                    game.move(direction)

        draw(screen, game, config, fonts)
        pygame.display.flip()
        clock.tick(60)

    game.close()
    pygame.quit()


if __name__ == "__main__":
    main()
