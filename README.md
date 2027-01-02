# 2048 C 核心库设计说明

这份文档从“实现一个 2048 游戏需要解决什么问题”开始，逐步推出每个文件、每个函数为什么存在，以及这些函数如何组织。

阅读顺序建议按下面的设计过程走：

```text
棋盘上存数字
  → 需要棋盘容器和访问函数
  → 需要执行移动、合并和计分
  → 需要统计空格并放入新数字
  → 需要保存一个时刻的棋盘状态
  → 需要保存很多时刻并前后移动
  → 需要由链表管理这些状态
  → 需要把棋盘、历史和得分组合成一个游戏
```

随机数生成、输入输出、界面、胜负判断不属于 C 核心。

---

## 1. 最先要解决：棋盘上的数字放在哪里

### 1.1 需要保存什么

2048 棋盘是一个 `rows × cols` 的数字网格，每个格子可能是空或 `2、4、8、16…`。

这些数字都是 2 的幂。直接存实际数字会让合并时判断和计算更复杂，也容易超过较小的整数类型；存幂次更自然：

```text
实际值：   0    2    4    8    16    32
幂次：     0    1    2    3     4     5
```

因此需要一个格子值的类型：

```c
typedef uint8_t CellValue; /* 0 空，k 表示 2^k */
```

还需要一个得分类型。总分和快照分数都使用固定宽度的 `uint32_t`：

```c
typedef uint32_t ScoreType;
```

棋盘有行列数，所以用 `uint8_t` 保存 dimensions：

```c
typedef uint8_t PositionValueType;
```

### 1.2 组织成 Matrix 结构体

只有数字还不够，还需要知道“第几行、第几列”。把整个棋盘组织成矩阵：

```c
typedef struct {
    PositionValueType rows;
    PositionValueType cols;
    CellValue* data;
} Matrix;
```

这里选择一块连续的一维数组 `CellValue* data`，按行优先保存所有格子：

- 第 `r` 行、第 `c` 列的格子位于 `data[r * cols + c]`。
- 一维数组按“第 0 行全部列、第 1 行全部列、……”的顺序排列。
- 整个棋盘只需要一次 `malloc` 分配数据区，也只需要一次 `free`。
- 创建后所有值不再依赖外部输入数组。

这个选择被封装在 `matrix` 模块内部，其他模块不直接访问 `data`。

### 1.3 为了让其他模块访问棋盘，需要这些函数

其他模块不应该知道棋盘内部的布局。因此 `matrix` 必须提供：

| 需求 | 函数 | 目的 |
|---|---|---|
| 创建棋盘 | `matrix_create(rows, cols, data)` | 分配对象和连续数据区，支持指定一维初始数据或全空 |
| 销毁棋盘 | `matrix_destroy(self)` | 释放连续数据区和对象 |
| 读取一格 | `matrix_get_cell(self, r, c)` | 返回该格的幂次 |
| 写入一格 | `matrix_set_cell(self, r, c, value)` | 写入幂次 |
| 二维坐标转一维下标 | `static position_to_index` | 计算 `(size_t)r * cols + c`，供读写访问器共用 |

### 1.4 函数内部如何组织

```mermaid
flowchart TD
    CREATE["matrix_create(rows, cols, data)"]
    M1{"malloc Matrix?"}
    M2{"malloc rows * cols 个 CellValue?"}
    INIT{"data != NULL?"}
    COPY["memcpy 复制 rows * cols 个幂次"]
    ZERO["memset 为 VALUE_EMPTY"]
    FAIL1["返回 NULL"]
    FAIL2["free(self) / 返回 NULL"]
    SUCCESS["返回 Matrix*"]

    CREATE --> M1
    M1 -->|"否"| FAIL1
    M1 -->|"是"| M2
    M2 -->|"否"| FAIL2
    M2 -->|"是"| INIT
    INIT -->|"是"| COPY --> SUCCESS
    INIT -->|"否"| ZERO --> SUCCESS

    DESTROY["matrix_destroy(self)"] --> FP["free(self->data)<br/>free(self)"]
    GET["matrix_get_cell(self,r,c)"] --> IDX["idx = (size_t)r * cols + c"]
    IDX --> VALUE["返回 data[idx]"]
    SET["matrix_set_cell(self,r,c,value)"] --> IDX2["idx = (size_t)r * cols + c"]
    IDX2 --> WRITE["data[idx] = value"]
```

`matrix_create` 的关键执行顺序：

1. `malloc(Matrix)`，失败返回 `NULL`。
2. 保存 `rows`、`cols`。
3. 计算 `count = (size_t)rows * cols`，一次性分配 `count` 个 `CellValue`，失败时先 `free(self)`。
4. 根据 `data` 是否为空选择：
   - 非空：`memcpy(self->data, data, count * sizeof(CellValue))` 深拷贝；
   - 为空：`memset(self->data, VALUE_EMPTY, count * sizeof(CellValue))` 全部清空。
5. 返回 `Matrix*`。

细节：

- `data == NULL` 时生成空棋盘。
- `data != NULL` 时必须是按行优先排列的 `rows × cols` 个 `CellValue` 的一维数组；创建后外部修改原数组不影响棋盘。
- 不检查行列合法性，调用前应满足 `1 <= rows, cols <= 16`。
- `matrix_get_cell` 和 `matrix_set_cell` 不做坐标边界检查；内部用 `position_to_index` 计算 `(size_t)r * cols + c`，访问连续数组 `data[idx]`。
- 这一阶段使用的 `PositionValueType`、`CellValue`、`ScoreType` 最终放在 `native/api/types.h`，`VALUE_EMPTY` 放在常量模块。

### 1.5 对应文件

```text
native/api/matrix.h   对外声明 Matrix、访问函数、生命周期函数
native/engine/matrix.c       实现创建、销毁、访问；position_to_index 只在本文件使用
native/api/types.h    CellValue、PositionValueType、ScoreType 等共享类型
native/api/constants.h、native/engine/constants.c
                   VALUE_EMPTY、最大尺寸等共享常量
```

---

## 2. 有了棋盘，还需要执行移动规则

### 2.1 移动需要知道方向

2048 支持上下左右。把方向定义成枚举：

```c
typedef enum { UP, DOWN, LEFT, RIGHT } Direction;
```

移动时，每行或每列都从“靠近目标边的一端”开始，反向寻找其他非空格。因此需要知道沿某个方向每次扫描的下一个坐标。

需要的辅助数据类型：

```c
typedef enum {
    DELTA_MINUS = -1,
    DELTA_ZERO = 0,
    DELTA_PLUS = 1
} DeltaStep;

typedef struct {
    DeltaStep dr;
    DeltaStep dc;
} MoveDelta;

typedef struct {
    PositionIndexType r;
    PositionIndexType c;
} Position;
```

行/列索引用有符号的 `int8_t`，是为了让扫描越过棋盘时得到 `-1` 或 `rows/cols`，便于用统一的 `in_range` 判断退出。`Position`、`Cell`、`MoveResult` 等类型都属于共享类型，放入 `types.h`。

### 2.2 方向对应的反向扫描增量

移动 `UP` 时，结果要靠上，所以从顶行开始向下找非空格；移动 `DOWN` 时从底行向上找；左右同理。

因此常量模块保存一张按方向下标查询的扫描增量表：

```c
const MoveDelta ReverseDeltas[4] = {
    [UP]    = { .dr = DELTA_PLUS,  .dc = DELTA_ZERO },
    [DOWN]  = { .dr = DELTA_MINUS, .dc = DELTA_ZERO },
    [LEFT]  = { .dr = DELTA_ZERO,  .dc = DELTA_PLUS },
    [RIGHT] = { .dr = DELTA_ZERO,  .dc = DELTA_MINUS },
};
```

这里的 `Reverse` 表示“从移动目标边缘反向扫描”，并不是棋子的实际移动方向。

### 2.3 把移动拆成不同层次的问题

一次完整移动看起来是一个动作，但内部可以自然拆成四层：

```text
整盘移动
  └─ 每行或每列的起点
       └─ 单组移动并计分
            └─ 找下一个非空格
                 └─ 判断坐标是否仍在棋盘内
```

对应函数：

| 层次 | 函数 | 职责 |
|---|---|---|
| 整盘调度 | `move_logic(self, dir)` | 遍历所有行或列，汇总结果 |
| 组起点 | `static get_start_position(self, dir, idx)` | 根据方向和组索引求起点 |
| 单组处理 | `static move_group(self, start, dir)` | 对一个行或列压缩、合并、计分 |
| 查找非空格 | `static next_not_zero_cell(self, pos, dir, out)` | 沿扫描方向跳过空格，找到下一个非空格 |
| 范围判断 | `static inline in_range(self, pos)` | 判断坐标是否在矩阵内 |

### 2.4 模块内函数组织

```mermaid
flowchart TD
    ML["move_logic(self, dir)"]
    LIMIT["决定按列还是按行处理"]
    FOR{"还有下一组?"}
    START["get_start_position(dir, idx)"]
    GROUP["move_group(start, dir)"]
    SUM["汇总 moved 和 score"]
    RESULT["返回 MoveResult"]

    ML --> LIMIT --> FOR
    FOR -->|"是"| START --> GROUP --> SUM --> FOR
    FOR -->|"否"| RESULT

    GROUP --> NZ["next_not_zero_cell(p, dir, &next)"]
    NZ --> IR["in_range"]
    NZ --> GET1["matrix_get_cell"]
    GROUP --> GET2["matrix_get_cell(p)"]
    GROUP --> SET["matrix_set_cell"]
```

`move_logic` 本身只做：

```text
result = { moved = false, score = 0 }
limit = (dir == UP || dir == DOWN) ? cols : rows
for idx = 0 .. limit-1:
    start = get_start_position(self, dir, idx)
    group = move_group(self, &start, dir)
    if group.moved:
        result.moved = true
        result.score += group.score
return result
```

### 2.5 函数内部：`next_not_zero_cell`

```text
输入：当前位置 pos、方向 dir
next_pos = pos
delta = ReverseDeltas[dir]
循环：
    next_pos.r += delta.dr
    next_pos.c += delta.dc
    如果不在棋盘内 → 返回 false
    读取 next_pos 的 CellValue
    如果值 != VALUE_EMPTY：
        out->pos = next_pos
        out->v = 值
        返回 true
```

它从 `pos` 的下一格开始，不检查 `pos` 本身；跳过所有空格。返回值 `false` 表示扫描方向没有更多非空格。

### 2.6 函数内部：`move_group`

```mermaid
flowchart TD
    ENTER["进入 move_group<br/>p = start; moved=false; score=0"]
    LOOP{"in_range(p)?"}
    FIND["next_not_zero_cell(p, dir, &next)"]
    FOUND{"找到非空格?"}
    READ["v = matrix_get_cell(p)"]
    EMPTY{"v == VALUE_EMPTY?"}
    MOVE["p = next.v<br/>next = VALUE_EMPTY<br/>moved = true"]
    EQUAL{"v == next.v?"}
    MERGE["merged = v + 1<br/>p = merged<br/>next = VALUE_EMPTY<br/>moved = true<br/>score += SCORE_BASE << merged"]
    KEEP["p 和 next 保持不变"]
    ADVANCE["p += ReverseDeltas[dir]"]
    RET["返回 GroupResult"]
    BACK["继续同一个 p"]

    ENTER --> LOOP
    LOOP -->|"否"| RET
    LOOP -->|"是"| FIND --> FOUND
    FOUND -->|"否"| RET
    FOUND -->|"是"| READ --> EMPTY
    EMPTY -->|"是"| MOVE --> BACK
    EMPTY -->|"否"| EQUAL
    EQUAL -->|"是"| MERGE --> ADVANCE
    EQUAL -->|"否"| KEEP --> ADVANCE
    BACK --> LOOP
    ADVANCE --> LOOP
```

关键细节：

- `p` 为空时，把 `next` 的非零值搬过来，并把 `next` 清空；此时**继续处理同一个 `p`**，从而填满连续空格。
- `p` 非空且和 `next` 相等时合并：新幂次为 `v + 1`，新格子的真实值为 `2^(v+1)`，所以得分为 `SCORE_BASE << merged`。
- 合并后或值不同时，`p` 沿扫描增量前进一步。这样新生成的格子不会在同一次移动中继续合并。
- `moved` 只要发生搬运或合并就置为 `true`。
- 返回的 `GroupResult` 是该组是否变化和该组本次得分。

例子（向左移动）：

```text
[2,2,4,0] → [4,2,4,0]，得 4 分
[2,2,2,2] → [4,4,0,0]，得 4+4 分
[4,4,4,0] → [8,4,0,0]，得 8 分，新 8 不再参与本轮合并
```

### 2.7 这一阶段的文件

```text
native/api/logic.h     只公开 move_logic
native/engine/logic.c         实现移动，内部含四个 static 辅助函数
native/api/types.h     增加 Direction、MoveResult、Position 等
native/api/constants.h、native/engine/constants.c
                    增加 ReverseDeltas、SCORE_BASE
```

`logic` 不生成随机数字，不修改 `GameContext` 的累计总分，不保存历史；它只负责“给一个棋盘和一个方向，返回本次变化与得分”。

---

## 3. 移动后出现空格，需要放入一个新数字

### 3.1 先把随机选择留在调用方

C 核心不生成随机数。完整流程是：

```text
调用方查询空格数 → 调用方随机选择空格序号 idx 和 Tile
→ 调用 C 的 gen_tile 写入指定格子
```

这样：

- C 函数完全确定，可用固定 idx 做测试。
- 随机策略可由 Python、C++ 或其它调用方替换。
- 不必在 C 中维护 RNG 状态。

所以 2048 的“生成新数字”只需要两个确定性的动作：

1. 统计有多少空格。
2. 找到第 `idx` 个空格并写入调用方给出的幂次。

为了表示新数字，增加：

```c
typedef enum {
    TILE_2 = 1,
    TILE_4 = 2
} Tile;
```

C 层的 `TILE_2`、`TILE_4` 存储的是幂次；实际数字是 `2`、`4`。

### 3.2 tile 模块的函数与内部组织

```mermaid
flowchart TD
    subgraph COUNT["get_empty_count(self)"]
        C0["empty_count = 0"] --> CL{"还有格子?"}
        CL -->|"是"| CG["matrix_get_cell(r,c)"]
        CG --> CE{"值 == VALUE_EMPTY?"}
        CE -->|"是"| CINC["empty_count++"] --> CL
        CE -->|"否"| CL
        CL -->|"否"| CRET["返回 empty_count"]
    end

    subgraph ADD["gen_tile(self, idx, cell_value)"]
        G0["empty_count = 0<br/>按行优先扫描"] --> GL{"还有格子?"}
        GL -->|"是"| GG["matrix_get_cell(r,c)"]
        GG --> GE{"值 == VALUE_EMPTY?"}
        GE -->|"是"| GI{"empty_count == idx?"}
        GI -->|"是"| GS["matrix_set_cell(r,c,cell_value)<br/>返回 true"]
        GI -->|"否"| GINC["empty_count++"] --> GL
        GE -->|"否"| GL
        GL -->|"否"| GF["返回 false<br/>未写入任何格子"]
    end
```

| 函数 | 细节 |
|---|---|
| `get_empty_count(self)` | 双重循环扫描所有格子，统计值为 `VALUE_EMPTY` 的格子，返回 `size_t`；不修改棋盘 |
| `gen_tile(self, idx, cell_value)` | 同样的行优先扫描；每遇到空格，先检查当前计数是否等于 `idx`，相等就 `matrix_set_cell` 写入并返回 `true`；扫描结束仍未命中则返回 `false` |

注意：

- `idx` 是零基的“第几个空格”，不是矩阵的一维下标。
- `idx` 大于等于空格数时失败，失败不会修改任何格子。
- `cell_value` 通常由调用方传入 `TILE_2` 或 `TILE_4`；函数不额外校验。
- `gen_tile` 不维护历史、不累加总分。

对应文件：

```text
native/api/tile.h
native/engine/tile.c
```

---

## 4. 想回到过去，必须先把一个时刻保存下来

### 4.1 为什么需要快照

棋盘会被 `move_logic` 原地修改，历史记录不能只保存一个 `Matrix*` 指针，否则所有“旧状态”都会指向当前棋盘。

因此需要一个独立的数据结构保存某个时刻的副本：

```c
typedef struct {
    PositionValueType rows;
    PositionValueType cols;
    ScoreType score;
    CellValue* data;
} MatrixState;
```

它保存：

- 当时棋盘的行列数；
- 当时累计总分；
- 当时每个格子的幂次值，按行优先复制到一维数组。

行优先索引：

```c
idx = (size_t)r * cols + c;
```

快照不依赖 `Matrix` 当前的行指针布局，所以它是独立副本。

### 4.2 快照需要哪些函数

| 需求 | 函数 | 行为 |
|---|---|---|
| 创建快照 | `matrix_state_save(self, score)` | 分配 `MatrixState` 和连续数组，逐格读取 `Matrix`，返回新快照 |
| 恢复棋盘 | `matrix_state_load(self, state)` | 按行优先索引，把快照逐格写回矩阵 |
| 释放快照 | `matrix_state_destroy(state)` | 先释放 `data`，再释放结构体本身 |

### 4.3 函数内部组织

```mermaid
flowchart TD
    SAVE["matrix_state_save(self, score)"]
    S1{"malloc MatrixState?"}
    S2{"malloc rows*cols 字节?"}
    F1["返回 NULL"]
    F2["free(state)<br/>返回 NULL"]
    META["保存 rows、cols、score"]
    LOOP["r 从 0 到 rows-1<br/>c 从 0 到 cols-1"]
    READ["matrix_get_cell(self, r, c)"]
    WRITE["state->data[r*cols+c] = v"]
    RET["返回 state"]

    SAVE --> S1
    S1 -->|"否"| F1
    S1 -->|"是"| S2
    S2 -->|"否"| F2
    S2 -->|"是"| META --> LOOP --> READ --> WRITE
    WRITE -->|"还有格子"| LOOP
    WRITE -->|"完成"| RET

    LOAD["matrix_state_load(self, state)"] --> LLOOP["同样的 r、c 双重循环"]
    LLOOP --> LREAD["读 state->data[r*cols+c]"]
    LREAD --> LSET["matrix_set_cell(self,r,c,v)"]
    LSET -->|"继续"| LLOOP

    DESTROY["matrix_state_destroy(state)"] --> D1["free(state->data)"]
    D1 --> D2["free(state)"]
```

关键细节：

- `matrix_state_save` 是深拷贝，之后 `Matrix` 变化不影响快照。
- `matrix_state_save` 的第二次分配失败时释放已经分配的结构体，返回 `NULL`。
- `matrix_state_load` 不检查空指针和尺寸，要求快照与目标棋盘的 `rows`、`cols` 一致。
- `matrix_state_load` 只恢复矩阵格子，不直接修改任何地方保存的累计分；调用者需要在恢复后读取 `state->score` 并同步自己的 score。
- 这些规则使快照只关心数据，不关心历史如何保存。

对应文件：

```text
native/api/matrix_state.h
native/engine/matrix_state.c
```

---

## 5. 一份快照不够：需要一个可前后移动的有序序列

### 5.1 从需求推导容器

为了支持撤销和重做，历史快照需要：

1. 按发生顺序保存多个快照。
2. 从当前快照快速取得前一个和后一个快照。
3. 在当前位置追加新快照。
4. 删除当前位置之后的整个旧重做分支。
5. 从头部删除最旧快照实现容量限制。
6. 删除快照节点时自动释放 `MatrixState`。

数组可以保存顺序，但“在任意游标位置删除其后所有节点”和“O(1) 取得前后节点”使双向链表更合适。为了消除头尾空指针特判，再加入一个不保存业务数据的哨兵节点，得到**带哨兵的双向循环链表**。

这个容器不应该知道 `MatrixState` 是什么。它保存通用 `void* data`，只通过回调释放数据：

```c
typedef struct LinkedListNode {
    struct LinkedListNode* prev;
    struct LinkedListNode* next;
    void* data;
} LinkedListNode;

typedef struct {
    LinkedListNode sentinel;
    size_t length;
    void (*destroy_data)(void* data);
} LinkedList;
```

```mermaid
flowchart LR
    S["sentinel<br/>data=NULL"]
    N1["普通节点 1"]
    N2["普通节点 2"]
    N3["普通节点 N"]
    S -->|next| N1
    N1 -->|prev| S
    N1 -->|next| N2
    N2 -->|prev| N1
    N2 -->|next| N3
    N3 -->|prev| N2
    N3 -->|next| S
    S -->|prev| N3
```

空表时 `sentinel.prev == sentinel.next == &sentinel`，`length == 0`。

### 5.2 由操作需求推导函数

| 操作需求 | 函数 |
|---|---|
| 判断边界、首尾、计数 | `linked_list_sentinel`、`linked_list_head`、`linked_list_tail`、`linked_list_length`、`linked_list_is_empty` |
| 创建独立节点 | `linked_list_create_node` |
| 将未挂载节点连接到两个相邻节点之间 | `linked_list_link` |
| 将节点从链表摘下但暂不释放 | `linked_list_unlink` |
| 删除挂载节点并释放节点与数据 | `linked_list_remove` |
| 删除连续区间内的节点并释放其数据 | `linked_list_remove_range` |
| 释放未挂载节点及非 NULL 数据 | `linked_list_destroy_node` |
| 创建空表并保存释放回调 | `linked_list_create`，内部辅助 `static linked_list_create_empty` |
| 清空所有普通节点但保留链表对象 | `linked_list_clear` |
| 释放整条表和所有节点 | `linked_list_destroy` |
| 在头部或尾部插入 | `linked_list_push_front`、`linked_list_push_back` |
| 在任意锚点前后插入 | `linked_list_insert_before`、`linked_list_insert_after` |

高层插入函数只是对底层 `link` 的组合：

```text
push_back   → insert_before(sentinel) → link
push_front  → insert_after(sentinel)  → link
insert_before → link(anchor->prev, node, anchor)
insert_after  → link(anchor, node, anchor->next)
remove        → unlink → destroy_node
remove_range  → 一次摘除整个区间 → 逐个 destroy_node
clear         → remove_range(head, sentinel)
destroy       → clear → free(list)
```

### 5.3 模块内组织

```mermaid
flowchart TD
    CREATE["linked_list_create"] --> EMPTY["linked_list_create_empty"]
    CREATE --> STORE["保存 destroy_data"]
    NEW["linked_list_create_node"] --> INIT["prev=NULL; next=NULL; data=data"]

    PUSHB["linked_list_push_back"] --> IB["linked_list_insert_before"]
    PUSHF["linked_list_push_front"] --> IA["linked_list_insert_after"]
    IB --> LINK["linked_list_link"]
    IA --> LINK
    LINK --> PTR["设置 four links<br/>length++"]

    REMOVE["linked_list_remove"] --> UNLINK["linked_list_unlink"]
    UNLINK --> DN["linked_list_destroy_node"]
    DN --> HAS_DATA{"node->data != NULL?"}
    HAS_DATA -->|"是"| CB["list->destroy_data(node->data)"]
    HAS_DATA -->|"否"| FREE["free(node)"]
    CB --> FREE

    RANGE["linked_list_remove_range"] --> SPLICE["把 start 的前驱与 stop 接好"]
    SPLICE --> RANGE_LOOP["逐个保存 next、清空链接并 destroy_node，length--"]
    RANGE_LOOP --> RANGE_END["到达 stop，stop 保留"]
    CLEAR["linked_list_clear"] --> RANGE
    DESTROY["linked_list_destroy"] --> CLEAR
    DESTROY --> FREELIST["free(list)"]
```

### 5.4 `link` 和 `unlink` 的内部动作

`linked_list_link(list, prev, node, next)` 要求 `prev` 和 `next` 原本相邻：

```text
node->prev = prev
node->next = next
prev->next = node
next->prev = node
list->length += 1
```

`linked_list_unlink(list, node)`：

```text
node->prev->next = node->next
node->next->prev = node->prev
node->prev = NULL
node->next = NULL
list->length -= 1
```

`unlink` 清空节点自身指针的目的：节点成为明确的“未挂载”状态，可以重新 `link` 或单独 `destroy_node`，不需要记住原来的邻居。这也是为什么把节点级操作公开：允许复用节点，而不是只能经 `remove` 一次性销毁。

节点生命周期图：

```mermaid
stateDiagram-v2
    state "未挂载：prev=NULL，next=NULL" as UNMOUNTED
    state "已挂载：prev/next 指向邻居" as MOUNTED

    [*] --> UNMOUNTED: linked_list_create_node
    UNMOUNTED --> MOUNTED: link / push / insert
    MOUNTED --> UNMOUNTED: unlink（保留 node 和 data）
    MOUNTED --> [*]: remove（unlink 后 destroy_node）
    UNMOUNTED --> [*]: destroy_node
    MOUNTED --> [*]: linked_list_destroy
```

### 5.5 所有权和不变式

- `LinkedList` 对象由 `linked_list_create` 分配，`linked_list_destroy` 最后 `free(list)`。
- 普通节点由 `linked_list_create_node` 分配，删除节点时才释放。
- `data` 不复制，不归节点申请；节点销毁时仅当 `data != NULL` 才通过 `destroy_data(data)` 释放。
- `data == NULL` 表示该节点没有需要释放的业务数据，此时跳过回调，仅释放节点本身。
- `destroy_data` 必须非空，回调必须与非 NULL `data` 的实际类型匹配；不要求回调能够处理 `NULL`。
- 不变式：`sentinel.next->prev == sentinel`、`sentinel.prev->next == sentinel`；普通节点前后链接互为反向；`length` 等于普通节点数量。
- `link` 要求节点未挂载、前后节点相邻；`unlink` 要求节点是已挂载的普通节点。重复挂载、重复摘除或传哨兵都是错误用法。
- `remove_range(start, stop)` 删除 `[start, stop)` 区间，`stop` 必须从 `start` 沿 `next` 可达且不被删除；区间内节点逐个释放，`length` 相应减少。
- `clear` 等价于 `remove_range(head, sentinel)`：销毁全部普通节点并把链表恢复为空表，但保留链表对象和 `destroy_data` 回调，之后可以继续使用。
- `destroy` 先调用 `clear`，再释放链表对象本身。

对应文件：

```text
native/api/linked_list.h
native/engine/linked_list.c
```

链表不依赖 `Matrix`、`MatrixState` 或 `History`；它是可独立复用的通用容器。

---

## 6. 把快照放进链表，得到历史记录

### 6.1 历史要保存什么

现在已经有：

- `MatrixState`：某一时刻的棋牌和分数；
- `LinkedList`：有前后指针和长度的通用节点序列。

历史需要把两者组合：

```c
typedef struct {
    LinkedList* list;
    LinkedListNode* current;
    size_t capacity;
} History;
```

每个普通节点的 `data` 是 `MatrixState*`；`current` 指向当前棋盘对应的快照节点。

### 6.2 由历史需求推导函数

| 历史需求 | 函数 | 内部职责 |
|---|---|---|
| 创建历史 | `history_create(list, capacity)` | 保存链表，`current` 指向哨兵，记录容量 |
| 销毁历史 | `history_destroy(history)` | 调 `linked_list_destroy` 释放所有节点和链表，再释放 `History` |
| 判断能否撤销/重做 | `history_can_undo`、`history_can_redo` | 比较 `current->prev` 或 `current->next` 是否为哨兵 |
| 取当前快照 | `history_current_state`、`history_current_state_score` | 返回 `current->data` 或该快照的分数 |
| 把当前快照写回棋盘 | `history_reload(history, matrix)` | 当前不是哨兵时调用 `matrix_state_load` |
| 记录新快照 | `history_record(history, matrix, score)` | 保存快照、创建节点、删旧重做分支、尾插、设 current、裁剪 |
| 撤销/重做 | `history_undo`、`history_redo` | 游标前后移动，然后调用 `history_reload` |
| 删除重做分支 | `static history_truncate` | 从 `current->next` 开始删除，直到哨兵 |
| 容量裁剪 | `static history_prune` | 长度超过容量时从头部删除最旧节点 |

### 6.3 游标模型

```mermaid
flowchart LR
    SENT["sentinel"]
    S0["S0<br/>最旧"]
    S1["S1"]
    S2["S2<br/>current"]
    S3["S3"]
    S4["S4<br/>最新"]

    SENT --- S0 --- S1 --- S2 --- S3 --- S4 --- SENT
    S2 -.->|"undo: current=prev"| S1
    S2 -.->|"redo: current=next"| S3
    classDef cur fill:#ffe08a,stroke:#b8860b,stroke-width:2px;
    class S2 cur
```

- `current` 之前的节点可撤销。
- `current` 之后的节点可重做。
- 撤销/重做只是移动 `current` 并恢复该快照，不删除节点。
- 空历史的 `current` 指向哨兵，哨兵的 `data == NULL`。
- `history_reload` 会检查 `current` 是否为哨兵，避免在空历史访问 NULL。

### 6.4 模块内部调用关系

```mermaid
flowchart TD
    HC["history_create"] --> SET["list, capacity 保存<br/>current = sentinel"]
    HD["history_destroy"] --> LK["linked_list_destroy(list)"] --> FREEH["free(history)"]

    HR["history_record(history, matrix, score)"]
    SAVE["matrix_state_save(matrix, score)"]
    NODE["linked_list_create_node(state)"]
    TRUNC["history_truncate"]
    APPEND["linked_list_push_back(list, node)"]
    SETCUR["current = node"]
    PRUNE["history_prune"]
    RTRUE["return true"]
    RFALSE["return false<br/>旧历史不变"]

    HR --> SAVE --> S1{"state != NULL?"}
    S1 -->|"否"| RFALSE
    S1 -->|"是"| NODE --> S2{"node != NULL?"}
    S2 -->|"否"| FREE1["matrix_state_destroy(state)"] --> RFALSE
    S2 -->|"是"| TRUNC --> APPEND --> SETCUR --> PRUNE --> RTRUE

    TRUNC --> REM1["linked_list_remove_range(list, current->next, sentinel)"]
    REM1 --> APPEND

    PRUNE --> PCHK{"capacity == 0?"}
    PCHK -->|"是"| RTRUE
    PCHK -->|"否"| PLEN{"length > capacity?"}
    PLEN -->|"是"| REM2["linked_list_remove(list, linked_list_head(list))"] --> PLEN
    PLEN -->|"否"| RTRUE

    RELOAD["history_reload(history, matrix)"] --> CHECK{"current == sentinel?"}
    CHECK -->|"是"| RF["return false"]
    CHECK -->|"否"| LOAD["matrix_state_load(matrix, current->data)"] --> RT["return true"]

    UNDO["history_undo(history, matrix)"] --> PREV["current = current->prev"] --> RELOAD
    REDO["history_redo(history, matrix)"] --> NEXT["current = current->next"] --> RELOAD
```

### 6.5 `history_record` 函数内部步骤

```text
history_record(history, matrix, score)
1. state = matrix_state_save(matrix, score)
       失败 → return false
2. node = linked_list_create_node(state)
       失败 → matrix_state_destroy(state); return false
3. history_truncate(history)
       调用 linked_list_remove_range(list, current->next, sentinel)
       一次删除 [current->next, sentinel) 的旧重做节点
4. linked_list_push_back(list, node)
5. current = node
6. history_prune(history)
       capacity != 0 时：
       while linked_list_length(list) > capacity:
           linked_list_remove(list, linked_list_head(list))
7. return true
```

为什么先分配再删除旧重做分支：

- 只有 `matrix_state_save` 和 `linked_list_create_node` 会失败。
- 若先 `truncate` 再分配，分配失败会使原来的重做分支永久丢失。
- 先分配成功后，后续都是无内存分配失败的指针操作，能保证新状态完整提交。
- 新快照分配失败时旧历史完全不变；链表节点分配失败时会释放刚创建的快照。

### 6.6 撤销和重做

```text
history_undo(history, matrix):
    current = current->prev
    history_reload(history, matrix)

history_redo(history, matrix):
    current = current->next
    history_reload(history, matrix)
```

调用前必须保证 `history_can_undo` / `history_can_redo` 为真。`history_undo` 和 `history_redo` 不修改累计总分，它们只改棋盘；累计总分由 `game` 包装函数同步。

对应文件：

```text
native/api/history.h
native/engine/history.c
```

---

## 7. 最后把棋盘、移动、新数字和历史组合成游戏

### 7.1 游戏上下文

现在组件已经齐了，需要一个对象把一局游戏的当前状态组合起来：

```c
typedef struct {
    Matrix* matrix;
    History* history;
    ScoreType score;
} GameContext;
```

- `matrix`：当前棋盘。
- `history`：历史游标和所有快照。
- `score`：当前棋盘对应的累计总分。

### 7.2 游戏层需要哪些函数

| 功能 | 函数 | 内部调用的函数 |
|---|---|---|
| 创建整局游戏 | `game_create(rows, cols, capacity)` | `matrix_create`、`linked_list_create`、`history_create` |
| 释放整局游戏 | `game_destroy(game)` | `history_destroy`、`matrix_destroy`、`free` |
| 读累计分 | `game_get_score` | 直接返回 `game->score` |
| 读格子 | `game_get_cell_value` | `matrix_get_cell` |
| 写格子 | `game_set_cell_value` | `matrix_set_cell` |
| 读空格数 | `game_get_empty_count` | `get_empty_count` |
| 移动 | `game_move` | `move_logic`，成功后累加 `result.score` |
| 恢复当前快照 | `game_reload` | `history_reload`，再 `history_current_state_score` 同步 score |
| 保存快照事务 | `game_record` | `history_record`，失败调用 `game_reload` |
| 落子事务 | `game_place_tile` | `gen_tile`，失败调用 `game_reload` |
| 撤销 | `game_undo` | `history_can_undo`、`history_undo`、`history_current_state_score` |
| 重做 | `game_redo` | `history_can_redo`、`history_redo`、`history_current_state_score` |
| 链表回调适配 | `static destroy_state(void*)` | `matrix_state_destroy` |

### 7.3 模块内部函数组织

```mermaid
flowchart TD
    GC["game_create(rows, cols, capacity)"]
    MC["matrix_create(rows,cols,NULL)"]
    LC["linked_list_create(destroy_state)"]
    HC["history_create(list, capacity)"]
    INIT["matrix/history 挂入 GameContext<br/>score = 0"]
    GCF["任一步失败<br/>逆序释放已经建立的对象"]

    GC --> MC
    MC -->|"成功"| LC
    MC -->|"失败"| GCF
    LC -->|"成功"| HC
    LC -->|"失败"| GCF
    HC -->|"成功"| INIT
    HC -->|"失败"| GCF

    GD["game_destroy(game)"]
    GD --> DH["history_destroy"]
    DH --> DS["链表回调 destroy_state"]
    GD --> DM["matrix_destroy"]
    GD --> FG["free(game)"]

    GM["game_move(game, dir)"] --> ML["move_logic(matrix, dir)"]
    ML --> MR{"result.moved?"}
    MR -->|"否"| FMF["return false"]
    MR -->|"是"| MADD["game->score += result.score<br/>return true"]

    GR["game_reload(game)"] --> HR["history_reload(history, matrix)"]
    HR --> HROK{"成功?"}
    HROK -->|"否"| GRF["return false"]
    HROK -->|"是"| GS["score = history_current_state_score<br/>return true"]

    GPL["game_place_tile(game, idx, value)"] --> TG["gen_tile(matrix, idx, value)"]
    TG --> TGROK{"成功?"}
    TGROK -->|"是"| TSUCCESS["return GAME_TRANSACTION_SUCCESS"]
    TGROK -->|"否"| GCALL["game_reload(game)"]
    GCALL --> TROLL{"回滚成功?"}
    TROLL -->|"是"| TROLLED["return GAME_TRANSACTION_FAILED_ROLLED_BACK"]
    TROLL -->|"否"| TFAIL["return GAME_TRANSACTION_FAILED_ROLLBACK_FAILED"]

    GREC["game_record(game)"] --> HREC["history_record(history,matrix,score)"]
    HREC --> RECOK{"成功?"}
    RECOK -->|"是"| RSUCCESS["return GAME_TRANSACTION_SUCCESS"]
    RECOK -->|"否"| RCALL["game_reload(game)"]
    RCALL --> RROLL{"回滚成功?"}
    RROLL -->|"是"| RROLLED["return GAME_TRANSACTION_FAILED_ROLLED_BACK"]
    RROLL -->|"否"| RFAIL["return GAME_TRANSACTION_FAILED_ROLLBACK_FAILED"]

    GU["game_undo(game)"] --> CANU{"history_can_undo?"}
    CANU -->|"否"| UFALSE["return false"]
    CANU -->|"是"| HU["history_undo(matrix)"] --> USYNC["score = current score<br/>return true"]

    GRD["game_redo(game)"] --> CANR{"history_can_redo?"}
    CANR -->|"否"| RFALSE["return false"]
    CANR -->|"是"| HRD["history_redo(matrix)"] --> RSYNC["score = current score<br/>return true"]
```

### 7.4 `game_create` 的内部顺序和失败回滚

```text
game_create(rows, cols, capacity)
1. 分配 GameContext
   失败 → NULL
2. matrix = matrix_create(rows, cols, NULL)
   失败 → free(game); return NULL
3. list = linked_list_create(destroy_state)
   失败 → matrix_destroy(matrix); free(game); return NULL
4. history = history_create(list, capacity)
   失败 → linked_list_destroy(list); matrix_destroy(matrix); free(game); return NULL
5. game->matrix = matrix
   game->history = history
   game->score = 0
6. return game
```

创建后的状态：

```text
棋盘为空
score = 0
History.current 指向哨兵
History.list 为空，destroy_data = destroy_state
没有初始快照
```

### 7.5 `game_move` 的职责

```text
game_move(game, direction)
  result = move_logic(game->matrix, direction)
  if result.moved == false:
      return false
  game->score += result.score
  return true
```

- 直接修改当前 `Matrix`。
- `MoveResult.score` 是本次得分，只有这里会把它加到 `GameContext.score`。
- 不落子、不记录历史。
- `false` 时棋盘和累计分都不变。

### 7.6 为什么要有 `game_reload`

棋盘变化后，如果落子或保存失败，需要恢复到上一次成功保存的 `current` 快照。

```text
game_reload(game)
  if !history_reload(history, matrix):
      return false
  game->score = history_current_state_score(history)
  return true
```

`history_reload` 只处理棋盘；`game_reload` 多了一步同步累计分。它不移动游标、不删除节点。

如果 `history->current` 是哨兵（历史上没有任何普通快照），`history_reload` 返回 `false`，`game_reload` 返回 `false`，不访问 `sentinel.data`。

### 7.7 为什么 `game_record` 和 `game_place_tile` 返回三态枚举

最初可能想用布尔值表示成功/失败，但失败不等于状态没变：

- 保存失败后可能成功回滚到旧快照。
- 保存失败后也可能**回滚不了**，例如首次保存时没有旧快照。

所以定义：

```c
typedef enum {
    GAME_TRANSACTION_SUCCESS,
    GAME_TRANSACTION_FAILED_ROLLED_BACK,
    GAME_TRANSACTION_FAILED_ROLLBACK_FAILED
} GameTransactionResult;
```

| 枚举值 | 含义 |
|---|---|
| `GAME_TRANSACTION_SUCCESS` | 本次操作成功 |
| `GAME_TRANSACTION_FAILED_ROLLED_BACK` | 操作失败，已成功恢复到 `current` 快照 |
| `GAME_TRANSACTION_FAILED_ROLLBACK_FAILED` | 操作失败，回滚也失败；通常没有当前快照 |

`game_record` 内部：

```text
调用 history_record(history, matrix, score)
成功 → GAME_TRANSACTION_SUCCESS
失败 → 调用 game_reload(game)
    成功 → GAME_TRANSACTION_FAILED_ROLLED_BACK
    失败 → GAME_TRANSACTION_FAILED_ROLLBACK_FAILED
```

`game_place_tile` 内部：

```text
调用 gen_tile(matrix, idx, value)
成功 → GAME_TRANSACTION_SUCCESS
失败 → 调用 game_reload(game)
    成功 → GAME_TRANSACTION_FAILED_ROLLED_BACK
    失败 → GAME_TRANSACTION_FAILED_ROLLBACK_FAILED
```

注意：

- `game_record` 的成功、失败都围绕快照提交，不负责随机落子。
- `game_place_tile` 成功后只写入一个格子，不保存快照，也不直接改总分。
- 如果 `game_move` 已经成功，落子失败并回滚，会把该次 `game_move` 造成的棋盘变化和累计分一起恢复。
- 回滚基线始终是历史里的 `current`。任何从上次记录之后尚未保存的手工修改也会被丢弃。
- 第一次保存时没有旧快照，因此失败返回 `FAILED_ROLLBACK_FAILED`，调用方需要销毁并重建游戏。

### 7.8 `game_undo` 和 `game_redo`

```text
game_undo(game):
  if !history_can_undo(game->history):
      return false
  history_undo(game->history, game->matrix)
  game->score = history_current_state_score(game->history)
  return true

game_redo(game):
  if !history_can_redo(game->history):
      return false
  history_redo(game->history, game->matrix)
  game->score = history_current_state_score(game->history)
  return true
```

`history_undo`/`history_redo` 自己会调用 `history_reload` 恢复棋盘；`game` 再补上累计分同步。直接调用历史函数不会自动完成这一步。

对应文件：

```text
native/api/game.h
native/engine/game.c
```

---

## 8. 模块之间如何协作：几个完整调用链

### 8.1 `game_move`：从门面到规则

```mermaid
flowchart TD
    A["调用方：game_move(game, dir)"] --> B["game_move"]
    B --> C["move_logic(matrix, dir)"]
    C --> D["get_start_position(dir, idx)"]
    C --> E["move_group(start, dir)"]
    E --> F["next_not_zero_cell"]
    F --> G["in_range / matrix_get_cell"]
    E --> H["matrix_get_cell / matrix_set_cell"]
    C --> I["MoveResult { moved, score }"]
    I --> J{"moved?"}
    J -->|"true"| K["game->score += result.score<br/>返回 true"]
    J -->|"false"| L["返回 false，score 不变"]
```

数据变化：`move_group` 原地改写 `Matrix`；`game_move` 汇总本次得分后加到 `game->score`。

### 8.2 `game_place_tile`：从门面到落子，再决定是否回滚

```mermaid
flowchart TD
    A["game_place_tile(game, idx, value)"] --> B["gen_tile(matrix, idx, value)"]
    B --> C["按行优先扫描空格"]
    C --> D{"找到第 idx 个空格?"}
    D -->|"是"| E["矩阵写入 cell_value<br/>返回 SUCCESS"]
    D -->|"否"| F["不写入格子<br/>调用 game_reload"]
    F --> G["history_reload(history, matrix)"]
    G --> H{"current 不是哨兵?"}
    H -->|"是"| I["matrix_state_load<br/>同步 score<br/>返回 FAILED_ROLLED_BACK"]
    H -->|"否"| J["返回 FAILED_ROLLBACK_FAILED"]
```

`gen_tile` 本身不修改历史；回滚只有在存在 `current` 快照时才成功。

### 8.3 `game_record`：保存快照及失败回退

```mermaid
flowchart TD
    A["game_record(game)"] --> B["history_record(history, matrix, score)"]
    B --> C["matrix_state_save"]
    C --> D{"state 分配成功?"}
    D -->|"否"| X["history_record 返回 false"]
    D -->|"是"| E["linked_list_create_node"]
    E --> F{"node 分配成功?"}
    F -->|"否"| Y["matrix_state_destroy(state)<br/>history_record 返回 false"]
    F -->|"是"| G["history_truncate"]
    G --> H["linked_list_push_back(list, node)"]
    H --> I["current = node"]
    I --> J["history_prune"]
    J --> K["history_record 返回 true"]
    K --> S["game_record 返回 SUCCESS"]
    X --> R["game_record 调用 game_reload"]
    Y --> R
    R --> T{"回滚成功?"}
    T -->|"是"| U["返回 FAILED_ROLLED_BACK"]
    T -->|"否"| V["返回 FAILED_ROLLBACK_FAILED"]
```

成功路径中的顺序必须保持：先成功分配快照和节点，之后才能截断旧重做分支，否则分配失败会丢失可重做的历史。

### 8.4 `game_undo`：游标、棋盘、累计分三者同步

```mermaid
flowchart TD
    A["game_undo(game)"] --> B["history_can_undo(history)"]
    B --> C{"current->prev 不是哨兵?"}
    C -->|"否"| D["返回 false，状态不变"]
    C -->|"是"| E["history_undo(history, matrix)"]
    E --> F["current = current->prev"]
    F --> G["history_reload(history, matrix)"]
    G --> H["matrix_state_load(matrix, current->data)"]
    H --> I["matrix_set_cell 逐格写回"]
    I --> J["history_current_state_score(history)"]
    J --> K["game->score = 新快照的 score"]
    K --> L["返回 true"]
```

`game_redo` 对称，使用 `history_can_redo`、`history_redo` 和 `current->next`。

### 8.5 `game_destroy`：资源释放顺序

```mermaid
flowchart TD
    A["game_destroy(game)"] --> B["history_destroy(game->history)"]
    B --> C["linked_list_destroy(list)"]
    C --> D["linked_list_clear → remove_range(head, sentinel)，逐个 destroy_node"]
    D --> E["destroy_state → matrix_state_destroy"]
    E --> F["free(MatrixState.data) → free(MatrixState)"]
    D --> G["free 每个 LinkedListNode"]
    C --> H["free(LinkedList)"]
    B --> I["free(History)"]
    A --> J["matrix_destroy(game->matrix)"]
    J --> K["free(Matrix.data) → free(Matrix)"]
    A --> L["free(GameContext)"]
```

不要单独释放 `game->history->list` 或某个快照，`game_destroy` 会沿所有权链统一清理。

---

## 9. 内存所有权

```mermaid
flowchart TB
    G["GameContext<br/>game_create / game_destroy"]
    M["Matrix<br/>matrix_create / matrix_destroy"]
    MD["Matrix.data<br/>一维连续 CellValue，按 r*cols+c 访问"]
    H["History<br/>history_create / history_destroy"]
    L["LinkedList<br/>linked_list_create / linked_list_destroy"]
    N["LinkedListNode<br/>普通快照节点"]
    S["MatrixState<br/>matrix_state_save / matrix_state_destroy"]
    SD["MatrixState.data<br/>行优先连续 CellValue"]

    G -->|"拥有"| M
    G -->|"拥有"| H
    M -->|"拥有"| MD
    H -->|"拥有"| L
    L -->|"拥有"| N
    N -->|"data 指向"| S
    S -->|"拥有"| SD
    H -.->|"current 借用某个节点"| N
```

- `GameContext` 拥有 `Matrix` 和 `History`，`game_destroy` 负责释放它们。
- `History` 拥有 `LinkedList`，`history_destroy` 调 `linked_list_destroy`。
- `LinkedList` 拥有所有普通节点；链表节点销毁时，仅 `data` 非 NULL 才用 `destroy_data` 回调释放业务数据，`data == NULL` 时跳过回调。
- 普通节点的 `data` 是 `MatrixState*`；历史链表的回调是 `destroy_state`。
- `MatrixState` 拥有 `data`；`matrix_state_destroy` 先释放 `data`，再释放结构体。
- `Matrix` 拥有一块连续的 `CellValue` 数据区；`matrix_destroy` 先 `free(data)`，再释放 `Matrix` 对象。
- `current` 只借用已有节点，不拥有节点，不负责释放。

---

## 10. 一个回合怎么完整执行

以下流程假定已经成功保存初始快照。

```text
1. 调用方：game_move(game, LEFT)
   - move_logic 原地修改棋盘
   - 返回 true 时累计 game->score
2. 调用方查询 game_get_empty_count
3. 调用方生成 idx（0 <= idx < empty_count）和 Tile
4. game_place_tile(game, idx, tile)
   - 成功：只写入格子；不累计分、不保存快照
   - 失败：game_reload 尝试回滚到 current
5. game_record(game)
   - 成功：保存新快照，current 指向新节点
   - 失败：game_reload 尝试回滚，返回三态枚举
```

完整调用图：

```mermaid
sequenceDiagram
    participant Client as 调用方
    participant Game as game
    participant Logic as logic
    participant Matrix as matrix
    participant Tile as tile
    participant History as history
    participant State as matrix_state
    participant List as linked_list

    Client->>Game: game_move(game, dir)
    Game->>Logic: move_logic(matrix, dir)
    loop 每个行/列组
        Logic->>Matrix: matrix_get_cell / matrix_set_cell
    end
    Logic-->>Game: MoveResult
    alt moved
        Game->>Game: score += result.score
        Game-->>Client: true
    else no change
        Game-->>Client: false
    end

    Client->>Game: game_place_tile(game, idx, value)
    Game->>Tile: gen_tile(matrix, idx, value)
    Tile->>Matrix: 扫描 matrix_get_cell
    alt 写入成功
        Tile->>Matrix: matrix_set_cell
        Tile-->>Game: true
        Game-->>Client: GAME_TRANSACTION_SUCCESS
    else 未找到空格
        Tile-->>Game: false
        Game->>History: history_reload(history, matrix)
        alt current 是普通快照
            History->>State: matrix_state_load(current->data)
            State->>Matrix: matrix_set_cell 恢复
            Game->>History: history_current_state_score
            Game->>Game: score = 快照分数
            Game-->>Client: GAME_TRANSACTION_FAILED_ROLLED_BACK
        else current 是哨兵
            History-->>Game: false
            Game-->>Client: GAME_TRANSACTION_FAILED_ROLLBACK_FAILED
        end
    end

    Client->>Game: game_record(game)
    Game->>History: history_record(history, matrix, score)
    History->>State: matrix_state_save(matrix, score)
    History->>List: linked_list_create_node(state)
    alt 成功
        History->>History: history_truncate()
        History->>List: linked_list_remove_range(旧重做节点区间)
        History->>List: linked_list_push_back(node)
        History->>History: current = node; history_prune()
        History->>List: linked_list_remove(超出容量的最旧节点)
        History-->>Game: true
        Game-->>Client: GAME_TRANSACTION_SUCCESS
    else 分配失败
        History-->>Game: false
        Game->>History: game_reload → history_reload
        alt current 是普通快照
            History->>State: matrix_state_load(current->data)
            State->>Matrix: 重写快照各格
            Game->>History: history_current_state_score
            Game->>Game: score = 快照分数
            Game-->>Client: GAME_TRANSACTION_FAILED_ROLLED_BACK
        else current 是哨兵
            History-->>Game: false
            Game-->>Client: GAME_TRANSACTION_FAILED_ROLLBACK_FAILED
        end
    end
```

初始化的第一次 `game_record` 失败时没有旧快照，返回 `GAME_TRANSACTION_FAILED_ROLLBACK_FAILED`；此时调用方应销毁游戏并重新创建。

---

## 11. 事务失败语义汇总

| 场景 | 返回值 | 棋盘和得分 |
|---|---|---|
| `game_move` 无变化 | `false` | 棋盘、score 不变 |
| `game_place_tile` 成功 | `GAME_TRANSACTION_SUCCESS` | `Matrix` 的对应空格被写入；score 不变 |
| `game_place_tile` 失败且 `game_reload` 成功 | `GAME_TRANSACTION_FAILED_ROLLED_BACK` | 恢复 `current` 的棋盘和 score |
| `game_place_tile` 失败且 `game_reload` 失败 | `GAME_TRANSACTION_FAILED_ROLLBACK_FAILED` | 无当前快照，保持当前状态 |
| `game_record` 成功 | `GAME_TRANSACTION_SUCCESS` | 新快照入历史，`current` 更新 |
| `game_record` 失败且回滚成功 | `GAME_TRANSACTION_FAILED_ROLLED_BACK` | 无新快照，恢复原 `current` 的棋盘和 score |
| `game_record` 失败且回滚失败 | `GAME_TRANSACTION_FAILED_ROLLBACK_FAILED` | 无新快照，当前状态不恢复 |
| `game_undo` 成功 | `true` | 棋盘和 score 恢复到前一个快照 |
| `game_undo` 无前驱 | `false` | 状态不变 |
| `game_redo` 成功 | `true` | 棋盘和 score 恢复到后一个快照 |
| `game_redo` 无后继 | `false` | 状态不变 |

`game_reload` 自己仍返回 `bool`：只表示当前快照是否成功恢复到棋盘和总分。事务三态是 `game_place_tile`、`game_record` 对这次尝试及回滚结果的封装。

---

## 12. 主要公开接口速查

### 12.1 game

```c
GameContext* game_create(PositionValueType rows, PositionValueType cols, size_t capacity);
void game_destroy(GameContext* game);
ScoreType game_get_score(const GameContext* game);
CellValue game_get_cell_value(const GameContext* game, PositionValueType r, PositionValueType c);
void game_set_cell_value(GameContext* game, PositionValueType r, PositionValueType c, CellValue value);
size_t game_get_empty_count(const GameContext* game);
bool game_move(GameContext* game, Direction dir);
bool game_reload(GameContext* game);
GameTransactionResult game_record(GameContext* game);
GameTransactionResult game_place_tile(GameContext* game, size_t idx, Tile value);
bool game_undo(GameContext* game);
bool game_redo(GameContext* game);
```

### 12.2 matrix

```c
Matrix* matrix_create(PositionValueType rows, PositionValueType cols,
                      const CellValue data[rows][cols]);
void matrix_destroy(Matrix* self);
CellValue matrix_get_cell(const Matrix* self, PositionValueType r, PositionValueType c);
void matrix_set_cell(Matrix* self, PositionValueType r, PositionValueType c, CellValue value);
```

### 12.3 logic 和 tile

```c
MoveResult move_logic(Matrix* self, const Direction dir);
size_t get_empty_count(const Matrix* self);
bool gen_tile(Matrix* self, size_t idx, Tile cell_value);
```

### 12.4 matrix_state

```c
MatrixState* matrix_state_save(const Matrix* self, ScoreType score);
void matrix_state_load(Matrix* self, const MatrixState* state);
void matrix_state_destroy(MatrixState* state);
```

### 12.5 history

```c
History* history_create(LinkedList* list, size_t capacity);
void history_destroy(History* history);
bool history_can_undo(const History* history);
bool history_can_redo(const History* history);
bool history_reload(History* history, Matrix* matrix);
bool history_record(History* history, Matrix* matrix, ScoreType score);
void history_undo(History* history, Matrix* matrix);
void history_redo(History* history, Matrix* matrix);
MatrixState* history_current_state(History* history);
ScoreType history_current_state_score(History* history);
```

### 12.6 linked_list

```c
/* 查询 */
LinkedListNode* linked_list_sentinel(LinkedList* list);
bool linked_list_is_sentinel(const LinkedList* list, const LinkedListNode* node);
size_t linked_list_length(const LinkedList* list);
bool linked_list_is_empty(const LinkedList* list);
LinkedListNode* linked_list_head(const LinkedList* list);
LinkedListNode* linked_list_tail(const LinkedList* list);
LinkedListNode* linked_list_prev(const LinkedListNode* node);
LinkedListNode* linked_list_next(const LinkedListNode* node);
void* linked_list_data(const LinkedListNode* node);

/* 节点与链接 */
LinkedListNode* linked_list_create_node(void* data);
void linked_list_destroy_node(LinkedList* list, LinkedListNode* node);
void linked_list_link(LinkedList* list, LinkedListNode* prev_node,
                      LinkedListNode* node, LinkedListNode* next_node);
void linked_list_unlink(LinkedList* list, LinkedListNode* node);
void linked_list_remove(LinkedList* list, LinkedListNode* node);
void linked_list_remove_range(LinkedList* list, LinkedListNode* start,
                              LinkedListNode* stop);

/* 容器 */
LinkedList* linked_list_create(void (*destroy_data)(void* data));
void linked_list_destroy(LinkedList* list);
void linked_list_clear(LinkedList* list);
void linked_list_push_back(LinkedList* list, LinkedListNode* back_node);
void linked_list_push_front(LinkedList* list, LinkedListNode* front_node);
void linked_list_insert_before(LinkedList* list, LinkedListNode* anchor,
                               LinkedListNode* before_node);
void linked_list_insert_after(LinkedList* list, LinkedListNode* anchor,
                              LinkedListNode* after_node);
```

---

## 13. 使用示例

### 13.1 创建和初始化

```c
GameContext* game = game_create(4, 4, 20);
if (game == NULL) {
    /* 分配失败 */
}

game_set_cell_value(game, 0, 0, 1); /* 真实值 2 */
game_set_cell_value(game, 1, 2, 2); /* 真实值 4 */

GameTransactionResult init = game_record(game);
if (init != GAME_TRANSACTION_SUCCESS) {
    /*
     * 首次保存失败时历史为空，没有旧快照，
     * 通常返回 GAME_TRANSACTION_FAILED_ROLLBACK_FAILED。
     * 应 game_destroy(game) 后重新创建。
     */
}
```

### 13.2 一个回合

```c
if (game_move(game, LEFT)) {
    size_t empty_count = game_get_empty_count(game);
    size_t idx = /* 调用方生成 0 <= idx < empty_count */;
    Tile value = /* TILE_2 或 TILE_4 */;

    GameTransactionResult place =
        game_place_tile(game, idx, value);

    if (place == GAME_TRANSACTION_SUCCESS) {
        GameTransactionResult saved = game_record(game);
        if (saved != GAME_TRANSACTION_SUCCESS) {
            /* 根据枚举值区分已回滚或回滚失败 */
        }
    } else if (place == GAME_TRANSACTION_FAILED_ROLLED_BACK) {
        /* idx 无效，但已经恢复到 current 快照 */
    } else {
        /* idx 无效且没有可恢复快照 */
    }
}
```

### 13.3 撤销、重做、销毁

```c
if (game_undo(game)) {
    /* 棋盘和 game->score 已恢复到前一个快照 */
}

if (game_redo(game)) {
    /* 棋盘和 game->score 已恢复到后一个快照 */
}

game_destroy(game);
```

---

## 14. 数据约定与注意点

### 14.1 幂次和得分

- `CellValue` 是 `uint8_t`，`0` 表示空，`k` 表示 `2^k`。
- `Tile` 在 C 层是幂次：`TILE_2=1`、`TILE_4=2`。
- `MoveResult.score` 只表示本次移动新增得分。
- `GameContext.score` 表示累计得分。
- `MatrixState.score` 保存快照时的累计得分。
- `matrix_state_load` 只恢复格子；`history_reload` 只恢复格子；`game_reload` 才同步累计分。

### 14.2 空历史

`game_create` 后 `History.current` 是哨兵，`sentinel.data == NULL`，没有普通快照。必须成功调用一次 `game_record` 才有撤销/回滚基线。`history_current_state` 和 `history_current_state_score` 只能在 `current` 指向普通节点时调用。

### 14.3 容量

- `capacity == 0`：不限历史长度。
- `capacity > 0`：包含当前快照在内最多保留 `capacity` 个节点。
- 新记录后若节点数超出容量，从头删除最旧节点。
- 已裁剪的节点不再存在，无法再撤销到那么早的状态。

### 14.4 调用前条件

- 行、列数量：`1 <= rows <= 16`、`1 <= cols <= 16`。
- 所有指针必须有效；`history_create` 的链表必须已正确设置 `destroy_data`。
- 读写格子时坐标必须合法；不要向无符号坐标参数传负数。
- `Direction` 必须是合法枚举值；`move_logic` 没有处理非法方向。
- `Tile` 应使用 `TILE_2`、`TILE_4`；`gen_tile` 不验证传入幂次。
- `history_undo`/`history_redo` 直接使用前必须调用 `history_can_undo`/`history_can_redo`。
- `matrix_state_load` 要求快照与目标棋盘尺寸一致。
- 链表仅在节点 `data != NULL` 时调用 `destroy_data`；`destroy_data` 必须非空，并与对应非 NULL `data` 的类型匹配，不需要处理 `NULL`。
- 当前实现不提供线程安全；链表“原子性”只是单线程 API 语义下无失败中途状态。

### 14.5 复杂度

| 操作 | 复杂度 |
|---|---:|
| `matrix_get_cell` / `matrix_set_cell` | O(1) |
| `matrix_create` / `matrix_destroy` | O(rows × cols) |
| `get_empty_count` / `gen_tile` | O(rows × cols) |
| `move_logic` | O(rows × cols) |
| `matrix_state_save` / `matrix_state_load` | O(rows × cols) |
| 链表查询、单节点插入/删除 | O(1) |
| `linked_list_remove_range` | O(k)，k 为被删除的节点数 |
| `linked_list_clear` | O(n) |
| `linked_list_destroy` | O(n) |
| `history_record` | O(rows × cols) 加裁剪删除的节点数 |
| `game_reload` / `game_undo` / `game_redo` | O(rows × cols) |

---

## 15. 构建

环境：Windows、MinGW-w64 GCC。

```cmd
cd /d "D:\学习资源\Cmain\2048面向对象版"
build.bat
```

等价命令：

```cmd
gcc -std=c11 -O2 -Wall -Wextra -Wpedantic ^
    -shared -o build\lib2048.dll ^
    src\constants.c src\linked_list.c src\matrix_state.c ^
    src\history.c src\tile.c src\logic.c src\matrix.c src\game.c ^
    -Wl,--export-all-symbols ^
    -Wl,--out-implib,build\lib2048.a
```

产物：

```text
build\lib2048.dll
build\lib2048.a     （DLL 的导入库）
```

### Python ctypes 绑定

```text
GameContext*        c_void_p
CellValue            c_uint8
ScoreType            c_uint32
size_t               c_size_t
Direction / Tile     c_int
GameTransactionResult c_int（可再转换为 Python IntEnum）
GameTransactionResult game_record(GameContext*)
GameTransactionResult game_place_tile(GameContext*, size_t, Tile)
```

`game_create` 的参数仍为 `(rows, cols, capacity)`。修改 C 函数签名或返回类型后，需要同步 `bindings.toml`、`c_api.py`、`game.py`/其它包装层，再重新构建并替换 DLL。

---

## 16. 总结：文件、函数和调用层次

```text
game.h / game.c
  职责：一整局游戏的生命周期、累计分、事务与回滚
  入口函数：
    game_create        → matrix_create → linked_list_create → history_create
    game_move          → move_logic → 成功后累加 score
    game_place_tile    → gen_tile → 失败时 game_reload
    game_record        → history_record → 失败时 game_reload
    game_reload        → history_reload → 同步 score
    game_undo/redo     → history_can → history_undo/redo → 同步 score
    game_destroy       → history_destroy → matrix_destroy → free(game)

history.h / history.c
  职责：游标、快照序列、撤销重做、容量裁剪
  入口函数：
    history_record     → matrix_state_save + linked_list_create_node
                          + history_truncate + linked_list_push_back
                          + history_prune
    history_undo/redo  → 移动 current + history_reload
    history_reload     → matrix_state_load

linked_list.h / linked_list.c
  职责：通用节点序列
  push_back/front → insert_before/after → linked_list_link
  linked_list_remove → linked_list_unlink → linked_list_destroy_node
  linked_list_remove_range → 一次摘链 → 逐个 destroy_node
  linked_list_clear → remove_range(head, sentinel)
  linked_list_destroy → clear → free(list)

matrix_state.h / matrix_state.c
  职责：单份状态快照
  save → malloc + 逐格 matrix_get_cell
  load → 逐格 matrix_set_cell
  destroy → free(data) + free(state)

logic.h / logic.c
  职责：移动规则
  move_logic → get_start_position → move_group
  move_group → next_not_zero_cell → in_range + matrix_get_cell
  move_group 写回：matrix_set_cell；合并时累计 score

tile.h / tile.c
  职责：确定性的新数字放置
  get_empty_count → 扫描 matrix_get_cell
  gen_tile → 扫描 matrix_get_cell；命中后 matrix_set_cell

matrix.h / matrix.c
  职责：棋盘存储和访问
  matrix_create → malloc(count) → memcpy 或 memset
       alloc 失败 → free(self) 返回 NULL
  matrix_destroy → free(self->data) → free(self)
  position_to_index → (size_t)r * cols + c
  matrix_get_cell / matrix_set_cell → data[r*cols+c]
```

整份代码的组织原则就是：**从功能需求确定模块职责，再从模块职责确定公开函数，把可复用的细节下沉为 `static` 辅助函数；跨模块时只沿依赖方向调用更低层的公开函数。**
