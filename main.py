from .src.ui import pygame,load_config,Game,WINDOW_WIDTH,MARGIN,GAP,HEADER_HEIGHT,load_font,DIRECTION_KEYS,draw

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
