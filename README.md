# 2048 C 核心库

一个使用 C11 编写、通过标准 C ABI 对外提供接口的 2048 游戏核心库。它可以编译为 Windows 动态链接库，也可以直接把源码集成进 C/C++ 项目或被其它支持 C ABI 的语言调用。

核心库负责棋盘、移动规则、落子、计分和可选的历史扩展；随机数、界面、文件读写及胜负策略由调用方负责。

## 功能

- 创建和销毁棋盘对象。
- 执行上下左右四个方向的压缩、合并和单次计分。
- 按幂次保存格子值；支持合法尺寸 `1～16` 行/列棋盘。
- 统计空格数量，按“第几个空格”放置新数字。
- 通过 `GameConfig` 选择是否加载历史模块。
- 可选历史模块提供快照保存、恢复、撤销、重做和容量裁剪。
- `game_record`、`game_place_tile` 失败时通过 `rollback_ok` 报告回滚是否成功。
- C 层不产生随机数，随机下标和数字由调用方传入，便于测试和替换随机策略。

## 架构

```mermaid
flowchart TB
    CALLER["调用方<br/>C / C++ 直接调用 · Python ctypes · 其他 FFI"]

    subgraph CORE["核心游戏（不依赖历史实现）"]
        GAME["game<br/>棋盘 / 移动 / 落子 / 计分"]
        LOGIC["logic<br/>压缩 / 合并 / 单次计分"]
        TILE["tile<br/>空格查询 / 落子"]
        MATRIX["matrix<br/>棋盘存储 / 单格访问"]
        BASE["types / constants<br/>基础类型与只读常量"]
    end

    subgraph OPTIONAL["可选历史模块"]
        MODULE["game_module_history<br/>函数指针适配层"]
        HISTORY["history<br/>HistoryModule 快照与游标"]
        STATE["matrix_state<br/>棋盘快照"]
        LIST["linked_list<br/>通用双向循环链表"]
    end

    CALLER -->|"公开 C API"| GAME
    CALLER -->|"创建并放入配置"| MODULE
    GAME -.->|"GameConfig.history（可为 NULL）"| MODULE
    MODULE --> HISTORY
    HISTORY --> STATE
    HISTORY --> LIST
    HISTORY --> MATRIX
    STATE --> MATRIX
    GAME --> LOGIC
    GAME --> TILE
    GAME --> MATRIX
    LOGIC --> MATRIX
    TILE --> MATRIX
    MATRIX --> BASE
    LOGIC --> BASE
    TILE --> BASE
```

几个关键点：

- `GameConfig` 定义在 `game.h`，其中只有一个可选的 `history` 模块指针。
- `GameContext` 保存 `Matrix*`、`score` 和 `const GameConfig* config`。
- `game.c` 不包含 `history.h`，不直接调用 `history_record` 等实现符号；它通过 `GameModuleHistory` 中的函数指针调用历史能力。
- `game_module_history` 是可选的适配层，内部使用现有的 `HistoryModule`、`MatrixState` 和 `LinkedList`。
- 这里不是操作系统级的动态加载库，而是 C 语言中的依赖注入：由调用方创建模块并放入配置。

## 目录

| 路径 | 作用 |
|---|---|
| [include/types.h](include/types.h) | 方向、坐标、格子值、得分、移动结果等基础类型 |
| [include/constants.h](include/constants.h) | 方向增量、计分基数、尺寸上限、空格值 |
| [include/matrix.h](include/matrix.h) | 棋盘对象与访问接口声明 |
| [include/logic.h](include/logic.h) | 移动规则接口声明 |
| [include/tile.h](include/tile.h) | 空格统计与落子接口声明 |
| [include/game.h](include/game.h) | `GameConfig`、`GameContext` 和核心游戏接口声明 |
| [include/game_module_history.h](include/game_module_history.h) | 可选历史模块的结构、创建与销毁接口 |
| [include/history.h](include/history.h) | `HistoryModule` 结构和底层历史操作声明 |
| [include/matrix_state.h](include/matrix_state.h) | 快照结构与接口声明 |
| [include/linked_list.h](include/linked_list.h) | 通用链表结构与接口声明 |
| [src/constants.c](src/constants.c) | 常量定义 |
| [src/matrix.c](src/matrix.c) | 棋盘创建、销毁和单格访问 |
| [src/logic.c](src/logic.c) | 压缩、合并、计分实现 |
| [src/tile.c](src/tile.c) | 空格统计与确定性落子实现 |
| [src/game.c](src/game.c) | 核心游戏功能和可选模块调度 |
| [src/game_module_history.c](src/game_module_history.c) | 历史模块适配与生命周期管理 |
| [src/history.c](src/history.c) | 历史记录、撤销重做、裁剪实现 |
| [src/matrix_state.c](src/matrix_state.c) | 快照保存、恢复、销毁实现 |
| [src/linked_list.c](src/linked_list.c) | 通用链表实现 |
| [build.bat](build.bat) | MinGW GCC 的 Windows DLL 构建脚本 |

函数级 Doxygen 注释集中在 `.c` 实现文件；头文件保留文件、结构体、字段和类型说明。

## 数据约定

| 类型 | 底层类型 | 说明 |
|---|---|---|
| `CellValue` | `uint8_t` | 格子的幂次；`0` 表示空格，`k` 表示真实数字 `2^k` |
| `VALUE_EMPTY` | `const CellValue` | 空格值，恒为 `0` |
| `ScoreType` | `unsigned int` | 累计总分或移动得分 |
| `PositionIndexType` | `int8_t` | 行列坐标；扫描时允许出现 `-1` |
| `PositionValueType` | `uint8_t` | 行数或列数 |
| `Tile` | 枚举 | C 层使用幂次：`TILE_2=1`、`TILE_4=2` |
| `Direction` | 枚举 | `UP=0、DOWN=1、LEFT=2、RIGHT=3` |
| `MoveResult` | 结构体 | `moved` 表示是否变化，`score` 只表示本次移动新增得分 |
| `MatrixState` | 结构体 | 棋盘尺寸、累计总分和行优先一维格子数组 |

高层绑定（例如 Python 的 `Game` 包装类）通常把格子转换成实际数字 2、4、8……并且在调用 C 的落子接口时将实际数字转换回幂次。`MoveResult.score` 是单次移动得分，`GameContext.score` 和 `MatrixState.score` 才是累计总分。

## 构建

环境：Windows、MinGW-w64 GCC。加载 DLL 的进程必须与 DLL 位数一致（通常为 64 位）。

包含可选历史模块的完整构建：

```cmd
cd /d "D:\学习资源\Cmain\2048面向对象版"
build.bat
```

构建脚本等价于：

```cmd
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic ^
    -shared -o build\lib2048.dll ^
    src\constants.c src\linked_list.c src\matrix_state.c ^
    src\history.c src\game_module_history.c ^
    src\tile.c src\logic.c src\matrix.c src\game.c ^
    -Wl,--export-all-symbols ^
    -Wl,--out-implib,build\lib2048.a
```

生成：

```text
build\lib2048.dll
build\lib2048.a
```

只构建核心游戏、不包含历史模块时，可以不编译：

```text
src\game_module_history.c
src\history.c
src\matrix_state.c
src\linked_list.c
```

例如：

```cmd
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic ^
    -shared -o build\lib2048core.dll ^
    src\constants.c src\matrix.c src\logic.c src\tile.c src\game.c ^
    -Wl,--export-all-symbols
```

修改 C 源码后，需要重新构建并同步 `lib2048.dll` 及调用方绑定。

## 调用方式

| 调用方 | 调用方式 |
|---|---|
| C / C++ | 包含 `include` 下的头文件，链接 `lib2048.dll` 的导入库 `lib2048.a`，或直接把源文件加入工程 |
| Python | 用 `ctypes.CDLL` 加载 DLL 并设置函数签名 |
| 其它语言 | 只要支持调用 C ABI 的 FFI，就可以加载 DLL；保存 `GameContext*` 为不透明句柄 |

核心 `game` 接口可以在不链接历史实现的情况下使用。若需要历史功能，调用方额外创建 `GameModuleHistory` 并放入 `GameConfig`。

### Python ctypes 绑定注意

当前 C API 的 `game_create` 参数是 `(rows, cols, config)`，不是旧版的 `(rows, cols, capacity)`。使用 ctypes 时需要同步：

| C 类型 | ctypes 类型 |
|---|---|
| `GameContext*`、`GameModuleHistory*` | `ctypes.c_void_p` |
| `const GameConfig*` | 指向对应 `ctypes.Structure` 的指针，或按不透明指针传递 |
| `bool*` | `ctypes.POINTER(ctypes.c_bool)`，实参用 `ctypes.byref(...)` |
| `GameConfig` | 含有一个 `c_void_p` 类型 `history` 字段的 `ctypes.Structure` |

Python 侧还需绑定 `game_module_history_create(size_t) -> void*` 和 `game_module_history_destroy(void*) -> void`。在 Python 绑定同步到新签名之前，不应加载重新构建的 DLL。

## 模块使用方式

### 1. 启用历史模块

```c
#include "game.h"
#include "game_module_history.h"

GameModuleHistory* history_module =
    game_module_history_create(20);

if (history_module == NULL) {
    /* 模块分配失败 */
}

GameConfig config = {
    .history = history_module,
};

GameContext* game = game_create(4, 4, &config);

if (game == NULL) {
    game_module_history_destroy(history_module);
    /* 棋盘或上下文分配失败 */
}
```

`GameConfig` 和 `history_module` 都必须比 `GameContext` 活得更久。`game_module_history_create` 内部会创建 `LinkedList` 和 `HistoryModule`，并填充 `record`、`reload`、`undo`、`redo` 回调。

### 2. 不启用历史模块

```c
GameContext* game = game_create(4, 4, NULL);
```

此时：

- `game_move`、`game_place_tile`、棋盘读写、得分查询仍可使用。
- `game_record` 返回 `false`，`rollback_ok` 为 `false`。
- `game_reload`、`game_undo`、`game_redo` 返回 `false`。
- `game_place_tile` 失败时没有历史可回滚，`rollback_ok` 为 `false`。

### 3. 销毁顺序

```c
game_destroy(game);
game_module_history_destroy(history_module);
```

`Game` 只借用配置指针，不负责销毁 `GameConfig` 或其中模块。

## 使用流程

以下流程以启用历史模块为前提。

### 1. 创建游戏

```c
GameModuleHistory* history_module =
    game_module_history_create(20);

GameConfig config = {
    .history = history_module,
};

GameContext* game = game_create(4, 4, &config);
```

创建后：

- 棋盘全空；
- 累计总分 `0`；
- 历史模块内部历史为空，`current` 指向哨兵；
- `game->config` 指向调用方传入的 `config`。

此时还没有初始快照，也没有初始数字。

### 2. 初始化棋盘

可以让调用方生成初始落子，通过 `game_set_cell_value` 或 `game_place_tile` 写入棋盘，然后显式调用一次 `game_record`：

```c
game_set_cell_value(game, 0, 0, 1); /* 幂次 1，即数字 2 */
game_set_cell_value(game, 1, 2, 2); /* 幂次 2，即数字 4 */

bool rollback_ok = false;
if (!game_record(game, &rollback_ok)) {
    /* 首次保存失败：rollback_ok == false，没有旧快照可恢复 */
}
```

也可以先在高层次绑定中用随机下标和随机数字放入若干初始数字，全部放完以后只记录一次初始快照。

第一次保存时历史为空，`current` 指向哨兵。如果此时 `game_record` 失败，`game_reload` 返回 `false`，没有旧状态可恢复，调用方应销毁并重新创建游戏对象。只有在初始快照成功保存之后，普通回合才具备回滚基线。

### 3. 一次移动

```c
if (game_move(game, LEFT)) {
    size_t empty_count = game_get_empty_count(game);
    size_t idx = /* 调用方随机生成：0 <= idx < empty_count */;
    Tile value = /* 调用方随机选择 TILE_2 或 TILE_4 */;

    bool place_rollback_ok = false;
    if (!game_place_tile(game, idx, value, &place_rollback_ok)) {
        /* 落子失败：place_rollback_ok 表示是否已恢复到 current 快照 */
    } else {
        bool record_rollback_ok = false;
        if (!game_record(game, &record_rollback_ok)) {
            /* 保存失败：record_rollback_ok 表示是否已回滚 */
        }
    }
}
```

职责分离：

- `game_move`：执行移动，成功时累加 `game->score`，不落子、不记录历史。
- `game_place_tile`：把指定的新数字放进第 `idx` 个空格，不记录历史；失败时尝试回滚。
- `game_record`：调用历史模块保存当前棋盘和累计总分；失败时尝试回滚。
- `game_reload`：通过历史模块恢复 `current` 快照的棋盘和总分，不移动游标。

如果 `game_move` 返回 `false`，本次没有移动或合并，不应生成新数字，也不应记录新快照。

`game_place_tile` 和 `game_record` 的最后一个参数都是必填的 `bool* rollback_ok` 输出指针：

| 函数返回值 | `*rollback_ok` | 含义 |
|---|---|---|
| `true` | `false` | 保存或落子成功，没有发生回滚 |
| `false` | `true` | 操作失败，棋盘和总分已恢复到 `current` 快照 |
| `false` | `false` | 操作失败，没有历史模块、没有可恢复快照，或回滚失败 |

恢复操作本身不创建快照，也不需要分配内存。如果未加载历史模块，`rollback_ok` 始终为 `false`。

一次完整回合（启用历史模块时）的成功与失败路径：

```mermaid
flowchart TD
    MOVE["game_move(game, dir)"] --> MOVED{"moved?"}
    MOVED -->|"false"| NOOP["返回 false<br/>棋盘和总分不变<br/>不落子、不记录"]
    MOVED -->|"true"| SCORE["累加本次得分<br/>返回 true"]
    SCORE --> RANDOM["调用方生成 idx 和 Tile"]
    RANDOM --> PLACE["game_place_tile(game, idx, value, &rollback_ok)"]
    PLACE --> PLACED{"写入成功?"}
    PLACED -->|"false"| BADIDX["返回 false<br/>rollback_ok 标记是否回滚成功"]
    PLACED -->|"true"| RECORD["game_record(game, &rollback_ok)"]
    RECORD --> SAVED{"模块保存成功?"}
    SAVED -->|"true"| DONE["本回合完成"]
    SAVED -->|"false"| REQUIRED["通过模块调用 reload<br/>恢复到 current 快照"]
    REQUIRED --> NORECORD["返回 false<br/>rollback_ok 标记是否回滚成功"]

    classDef fail fill:#f8d7da,stroke:#b02a37;
    classDef success fill:#d9f2e6,stroke:#198754;
    class NOOP,BADIDX,REQUIRED,NORECORD fail;
    class DONE success;
```

上图的两条失败路径都会通过历史模块尝试回滚。恢复要求已经存在一个已提交的 `current` 快照；初始化阶段首次保存失败时没有回滚基线，调用方应销毁并重建游戏对象。

### 4. 撤销和重做

```c
if (game_undo(game)) {
    /* 棋盘已恢复到上一个快照，game->score 已同步 */
}

if (game_redo(game)) {
    /* 棋盘已恢复到下一个快照，game->score 已同步 */
}
```

`game_undo`、`game_redo` 通过配置中的历史模块完成边界判断、棋盘恢复和总分同步。直接调用 `history_undo`、`history_redo` 时必须先检查 `history_can_undo`、`history_can_redo`，并手动同步棋盘所在对象的累计总分。

### 5. 销毁

```c
game_destroy(game);
game_module_history_destroy(history_module);
```

释放顺序：

```mermaid
flowchart LR
    A["game_destroy"] --> B["释放 GameContext 的 Matrix 和 GameContext 本身"]
    C["game_module_history_destroy"] --> D["HistoryModule"]
    D --> E["LinkedList 节点及 MatrixState"]
    E --> F["LinkedList 对象和历史数据"]
```

- `game_destroy` 只释放 `Matrix` 和 `GameContext`。
- `game_module_history_destroy` 释放 `HistoryModule`、所有快照和链表对象。
- `Game` 不拥有 `GameConfig` 或 `GameModuleHistory`，不要依赖 `game_destroy` 自动释放它们。

## 主要接口

### game 组合接口

| 函数 | 功能 |
|---|---|
| `game_create(rows, cols, config)` | 创建空棋盘和游戏上下文；`config` 可为 NULL |
| `game_destroy(game)` | 释放棋盘和 `GameContext`，不释放配置或历史模块 |
| `game_get_score(game)` | 读取当前累计总分 |
| `game_get_cell_value(game, r, c)` | 读取指定格子的幂次 |
| `game_set_cell_value(game, r, c, value)` | 直接写入格子幂次，不修改历史与总分 |
| `game_get_empty_count(game)` | 读取棋盘空格数量 |
| `game_move(game, dir)` | 执行移动，成功时累加得分 |
| `game_place_tile(game, idx, value, &rollback_ok)` | 放入数字；失败时尝试回滚，结果写入 `rollback_ok` |
| `game_record(game, &rollback_ok)` | 通过历史模块保存快照；失败时尝试回滚，结果写入 `rollback_ok` |
| `game_reload(game)` | 通过历史模块恢复到 `current` 快照并同步总分 |
| `game_undo(game)` | 通过历史模块撤销一步 |
| `game_redo(game)` | 通过历史模块重做一步 |

未配置历史模块时，`game_record`、`game_reload`、`game_undo`、`game_redo` 均返回 `false`，`game_place_tile` 失败时也不会回滚。

### game_module_history 可选模块

```c
typedef struct GameModuleHistory {
    void* ctx;

    bool (*record)(void* ctx, Matrix* matrix, ScoreType score);
    bool (*reload)(void* ctx, Matrix* matrix, ScoreType* score);
    bool (*undo)(void* ctx, Matrix* matrix, ScoreType* score);
    bool (*redo)(void* ctx, Matrix* matrix, ScoreType* score);
} GameModuleHistory;
```

| 函数 | 功能 |
|---|---|
| `game_module_history_create(capacity)` | 创建 `LinkedList`、`HistoryModule` 和适配模块；状态放在 `ctx` |
| `game_module_history_destroy(module)` | 销毁内部历史、快照、链表并释放模块 |

`capacity == 0` 表示历史长度不限制，正数表示最多保留的快照数（包含当前快照）。

### matrix 棋盘接口

- `matrix_create(rows, cols, data)`：创建并深拷贝初始数据；`data == NULL` 时创建空棋盘。
- `matrix_destroy(matrix)`：释放所有行和 Matrix 对象。
- `matrix_get_cell(matrix, r, c)`：读取单格幂次。
- `matrix_set_cell(matrix, r, c, value)`：写入单格幂次。

内部二维存储由 `matrix_get_cell`、`matrix_set_cell` 统一访问，其他模块不直接依赖 `Matrix.data`。

### logic 移动接口

```c
MoveResult move_logic(Matrix* self, Direction dir);
```

返回 `MoveResult`：

- `moved`：本次是否发生压缩或合并；
- `score`：本次合并产生的分数，不是累计总分。

### tile 空格与落子接口

- `get_empty_count(matrix)`：统计空格数量。
- `gen_tile(matrix, idx, value)`：按行优先找到第 `idx` 个空格并写入 `Tile`；找不到返回 `false`，棋盘不变。

### history 底层历史接口

- `history_create(list, capacity)`：为已创建的链表分配 `HistoryModule`；`capacity == 0` 表示不限制数量。
- `history_destroy(history)`：释放快照节点、链表对象和 `HistoryModule`。
- `history_record(history, matrix, score)`：保存快照；成功时清理旧重做分支、追加节点、移动游标并裁剪容量。
- `history_can_undo(history)`：是否存在前驱快照。
- `history_can_redo(history)`：是否存在后继快照。
- `history_reload(history, matrix)`：把 `current` 快照恢复到棋盘，不移动游标；`current` 为哨兵时返回 `false`。
- `history_undo(history, matrix)`：游标移到前驱，并把该快照恢复到棋盘。
- `history_redo(history, matrix)`：游标移到后继，并恢复棋盘。
- `history_current_state(history)`：读取当前快照指针；空历史时不能调用。
- `history_current_state_score(history)`：读取当前快照保存的总分。

通常通过 `game_module_history_*` 和 `game_*` 使用历史能力，不需要直接调用这一层。

### linked_list 通用链表接口

层内提供两级接口：

- 高层：`linked_list_create`、`linked_list_destroy`、`push_back`、`push_front`、`insert_before`、`insert_after`、`remove`。
- 节点级：`create_node`、`destroy_node`、`link`、`unlink`、`sentinel`、`head`、`tail`、`length`、`is_empty`。

链表特点：

- 内嵌哨兵的双向循环结构，空表时哨兵的 `prev`、`next` 都指向自己。
- `link/unlink` 不分配内存，前提满足时在单线程调用语义下原子完成。
- `unlink` 只摘除节点，不释放节点和 `data`，并把节点的 `prev`、`next` 置空，支持节点复用。
- `remove` 等价于摘除后销毁节点。
- `destroy_data` 必须非空，删除或销毁节点时会无条件调用它释放数据。
- 不同链表之间转移节点时，`destroy_data` 必须与节点数据类型兼容。

## 历史模型与容量

```mermaid
flowchart LR
    SENT["哨兵 sentinel"]
    S0["S0<br/>最旧快照"]
    S1["S1"]
    S2["S2<br/>current"]
    S3["S3"]
    S4["S4<br/>最新快照"]

    SENT --- S0 --- S1 --- S2 --- S3 --- S4 --- SENT
    S2 -.->|"撤销：current = current->prev"| S1
    S2 -.->|"重做：current = current->next"| S3

    classDef current fill:#ffe08a,stroke:#b8860b,stroke-width:2px;
    class S2 current
```

图中相邻节点之间是双向的 `prev/next` 连接；高亮的 `S2` 是当前的 `current`。

- `current` 之前的节点：可撤销。
- `current` 之后的节点：可重做。
- `history_undo`：`current = current->prev`，然后恢复棋盘。
- `history_redo`：`current = current->next`，然后恢复棋盘。
- 撤销后调用 `history_record`：先分配新快照和节点，成功后删除 `current` 后面的旧重做节点，再尾插新节点并让 `current` 指向它。
- `history_record` 分配失败时，旧历史（包括重做分支）保持有效。
- `capacity == 0`：历史长度不限制。
- `capacity > 0`：最多保留 `capacity` 个快照（包含当前快照），超出时从头删除最旧节点。

## 计数与分数语义

- C 的 `CellValue` 存幂次：`0` 空，`1=2`，`2=4`，`3=8`。
- `MoveResult.score`：本次移动新增得分。
- `GameContext.score`：当前累计总分。
- `MatrixState.score`：保存该快照时的累计总分。
- `history_record` 保存累计总分。
- `matrix_state_load` 只恢复棋盘格子，不修改 `GameContext.score`。
- 历史模块的 `reload`、`undo`、`redo` 回调在恢复棋盘后同步更新调用方传入的 `score`。
- `game_reload`、`game_undo`、`game_redo` 通过模块回调同步 `GameContext.score`。

## 内存与生命周期

```mermaid
flowchart TB
    CALLER["调用方"]
    G["GameContext<br/>game_create / game_destroy"]
    CFG["GameConfig<br/>history 可为 NULL"]
    M["Matrix<br/>matrix_create / matrix_destroy"]
    MD["Matrix.data<br/>逐行分配的 CellValue 数组"]
    MOD["GameModuleHistory<br/>game_module_history_create / destroy"]
    H["HistoryModule<br/>history_create / history_destroy"]
    L["LinkedList<br/>linked_list_create / linked_list_destroy"]
    N["LinkedListNode<br/>普通快照节点"]
    S["MatrixState<br/>matrix_state_save / matrix_state_destroy"]
    SD["MatrixState.data<br/>连续的一维 CellValue 数组"]

    CALLER -->|"拥有"| G
    CALLER -->|"拥有"| CFG
    CALLER -->|"拥有"| MOD
    G -->|"拥有"| M
    G -.->|"借用 const 指针"| CFG
    CFG -.->|"引用历史模块"| MOD
    M -->|"拥有"| MD
    MOD -->|"ctx 指向"| H
    H -->|"拥有"| L
    L -->|"包含普通节点"| N
    N -->|"data 指向"| S
    S -->|"拥有"| SD
    H -.->|"current 指向某个普通节点"| N
```

- `Game` 拥有 `Matrix` 和 `GameContext`，不拥有 `GameConfig` 或模块。
- `GameConfig` 通常放在调用方栈上；其生命周期必须覆盖 `GameContext`。
- `GameModuleHistory` 拥有内部的 `HistoryModule`；`HistoryModule` 拥有链表，链表节点拥有 `MatrixState`。
- [game_module_history.c](src/game_module_history.c) 中的 `destroy_state(void*)` 被设置为链表数据释放回调，节点删除时释放对应的 `MatrixState`。
- 销毁时应先调用 `game_destroy(game)`，再调用 `game_module_history_destroy(history_module)`。
- 销毁模块后，不应再通过任何旧 `GameContext` 调用 `game_record`、`game_reload`、`game_undo`、`game_redo` 或 `game_place_tile` 的失败回滚路径。
- 高层绑定通常把 `GameContext*` 作为不透明句柄，通过 API 访问；调用方不应自行 `free` C 分配的内部内存。

## 调用前条件与失败处理

C 核心函数倾向于信任调用者，不重复做防御性检查：

- `rows`、`cols` 必须满足 `1 <= rows <= 16`、`1 <= cols <= 16`。
- 所有传入的棋盘、历史、链表、快照和模块指针必须有效。
- `GameConfig`、其引用的模块以及模块的 `ctx` 必须比 `GameContext` 活得更久。
- 模块结构中的回调必须非空；通过 `game_module_history_create` 创建的实例会由工厂填好全部回调。
- 读写格子前，调用者必须保证 `r`、`c` 在范围内；通过无符号 C 类型绑定传参时（例如 ctypes 的 `c_uint8`），负坐标可能被转换，必须先校验。
- `history_undo` / `history_redo` 调用前，直接使用时应先确认 `history_can_undo` / `history_can_redo`；若历史为空，`current` 指向哨兵，不能恢复。
- `destroy_data` 必须非空，且与节点 `data` 的类型匹配。
- `matrix_state_load` 要求快照与棋盘尺寸一致。
- `game_place_tile`、`game_record` 的 `rollback_ok` 是必填输出指针，调用方必须提供有效的 `bool*`。函数返回 `true` 时，`*rollback_ok` 被置为 `false`；函数返回 `false` 时，`*rollback_ok` 表示回滚是否成功。
- 未配置历史模块时，`game_record`、`game_reload`、`game_undo`、`game_redo` 返回 `false`，不会修改棋盘或得分。
- `game_record` 保存失败时会通过模块调用 `reload`，把棋盘和总分恢复到 `current` 快照，但仍返回 `false`；回滚成功时 `rollback_ok` 为 `true`。如果没有已提交快照，`rollback_ok` 为 `false`。
- 当 `game_move` 成功但后续 `game_place_tile` 失败时，若存在历史模块和当前快照，`game_place_tile` 会自动回滚并返回 `false`；回滚结果见 `rollback_ok`。
- 初始数字放完后必须先成功调用一次 `game_record`，否则撤销和失败回滚都没有基线。

## 设计取舍

- **可选模块而非强绑定**：核心 `game` 只通过 `GameConfig.history` 中的函数指针使用历史功能，不直接链接历史实现。
- **确定性核心**：随机数由调用方传入，C 的移动、查询和落子均可独立测试。
- **存储封装**：棋盘内部布局只由 matrix 模块访问，未来可由二维行指针改为一维连续存储。
- **通用链表**：节点级 `link/unlink` 与高层 `push/remove` 并存，既支持日常操作也支持节点复用。
- **快照与游标解耦**：快照只描述棋盘和分数，链表负责保存顺序，`HistoryModule` 负责当前位置及撤销重做。
- **显式记录**：game 层不把落子和记录强绑定，调用层可按回合决定何时保存快照。
- **不提供线程安全**：多线程同时操作同一对象需要外部同步；链表操作的原子性是单线程 API 语义上的无失败完成，不是锁。
