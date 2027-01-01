import random
from c2048 import C2048Engine, Direction, GameTransactionResult, Tile
from rng import RandomSource

TILE_WEIGHTS = {
    Tile.TILE_2: 0.9, 
    Tile.TILE_4: 0.1
}

class Game(C2048Engine):
    def __init__(self, rows: int = 4, cols: int = 4, capacity: int = 20, target: int = 2048, initial_count: int = 2, rng: RandomSource[Tile] | None = None) -> None:
        if initial_count > rows * cols:
            raise ValueError("初始数字数量超过了棋盘空格数量")
        self.capacity = capacity
        self.initial_count = initial_count
        self.target = target

        if rng is None:
            self.rng = random.Random()
        else:
            self.rng = rng
        
        self.keep_playing = False

        for _ in range(initial_count):
            if not self.spawn_tile():
                raise ValueError("初始数字数量超过了棋盘空格数量")

        self.save()

    def spawn_tile(self) -> bool:
        empty_count = self.empty_count
        if empty_count == 0:
            return False

        idx = self.rng.randrange(empty_count)
        tile = self.rng.choices(tuple(TILE_WEIGHTS), weights=tuple(TILE_WEIGHTS.values()))[0]
        result = self.place_tile(idx, tile)
        if result != GameTransactionResult.GAME_TRANSACTION_SUCCESS:
            raise RuntimeError(f"生成新数字失败：{result.name}")
        return True

    def save(self) -> None:
        result = self.record()
        if result != GameTransactionResult.GAME_TRANSACTION_SUCCESS:
            raise RuntimeError(f"保存快照失败：{result.name}")

    def move(self, direction: Direction) -> bool:
        if self.is_lost or (self.has_won and not self.keep_playing):
            return False
        if not super().move(direction):
            return False

        self.spawn_tile()
        self.save()
        return True

    def continue_after_win(self) -> None:
        self.keep_playing = True

    @property
    def board(self) -> list[list[int]]:
        board = []
        for r in range(self.rows):
            row = []
            for c in range(self.cols):
                row.append(self[r, c])
            board.append(row)
        return board

    @property
    def has_won(self) -> bool:
        for row in self.board:
            for value in row:
                if value >= self.target:
                    return True
        return False

    @property
    def is_lost(self) -> bool:
        if self.empty_count > 0:
            return False

        for r in range(self.rows):
            for c in range(self.cols):
                value = self[r, c]
                if c + 1 < self.cols and value == self[r, c + 1]:
                    return False
                if r + 1 < self.rows and value == self[r + 1, c]:
                    return False
        return True



