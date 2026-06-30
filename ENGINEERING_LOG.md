# Lining_Car_6.0 工程日志

## 2026-05-25

### 修改 1：创建工程日志

- 在当前工程目录新增 `ENGINEERING_LOG.md`。
- 作用：记录后续每次代码修改的内容、目的和回滚方式，方便复盘与回滚。

### 修改 2：传感器误差归一化

- 修改 `get_error()`，将检测到黑线的传感器权重和除以 `activeCount`。
- 增加 `activeCount > 0` 判断，避免脱线时除以 0。
- 目的：让 `error` 表示黑线平均位置，而不是检测到的黑色面积总量。

### 修改 3：丢线确认改为时间阈值触发

- 将循环次数迟滞宏替换为时间阈值宏：
  - `LOST_LINE_TIME_MS 30UL`
  - `ON_LINE_TIME_MS 5UL`
- 将 `lostLineCount` 和 `onLineCount` 替换为基于 `millis()` 的 `lostLineStartTime` 和 `onLineStartTime`。
- 在短暂离线但尚未达到丢线时间阈值时，沿用 `last_error` 作为当前误差，避免将方向记忆清成 0。
- 目的：避免极短暂的传感器空窗立即触发丢线恢复。

### 回滚方式

- 回滚误差归一化：移除 `get_error()` 中的 `error /= activeCount`。
- 回滚时间阈值丢线确认：恢复 `LOST_LINE_THRESHOLD`、`ON_LINE_THRESHOLD`、`lostLineCount`、`onLineCount` 相关逻辑。

## 2026-05-26

### 修改 1：增加 PD 修正限幅

- 新增 `MAX_CORRECTION 80`，限制 PD 输出的最大差速修正量。
- 新增 `MAX_DERROR 1.2`，限制单次误差变化量进入 D 项的幅度。
- 在在线控制分支中，对 `derror` 和 `total_val` 分别执行 `constrain()`。
- 目的：降低外侧传感器触发或误差跳变时的瞬时猛打方向，缓解出弯后的反向过冲和震荡。

### 回滚方式

- 删除 `MAX_CORRECTION` 和 `MAX_DERROR` 宏。
- 删除在线控制分支中对 `derror` 和 `total_val` 的 `constrain()` 限制。

### 修改 2：评价最终速度最小 PWM 限制

- 当前在线控制分支中，用户新增了对最终电机输出的最小 PWM 限制：当 `left_speed` 的绝对值小于 `30` 时，将其提升到 `30` 或 `-30`。
- 该行为更接近“最小有效 PWM 限制”或“电机死区补偿”，不是传统意义上的最大限幅。
- 正面作用：可以避免内侧轮在小 PWM 下因电机死区、L298N 压降或机械阻力而停转，使低速修正更可预测。
- 风险：如果最小 PWM 过高，会增大最小转弯半径，削弱急弯能力；也可能让控制器本来想轻微减速或接近停止时，电机仍然被强制推动。
- 当前实现问题：右轮速度计算后，第二个判断仍然使用 `fabs(left_speed)` 并修改 `left_speed`，因此右轮实际上没有被做同样的最小 PWM 限制。
- 建议后续修正为独立判断 `right_speed`，并将阈值 `30` 提取为宏，例如 `MIN_EFFECTIVE_PWM 30`，方便调参和复盘。

### 回滚方式

- 删除在线控制分支中对最终 `left_speed` / `right_speed` 的最小 PWM 强制提升逻辑。

## 2026-05-27

### 修改 1：增加直线小误差区修正限幅

- 新增 `STRAIGHT_ERROR_LIMIT FIRST_LEVEL_WEIGHT`，将内侧传感器范围内的误差视为直线小误差区。
- 新增 `STRAIGHT_MAX_CORRECTION 45`，限制直线小误差区的最大差速修正量。
- 在线控制分支中根据 `fabs(error)` 选择限幅：
  - `fabs(error) <= STRAIGHT_ERROR_LIMIT` 时使用 `STRAIGHT_MAX_CORRECTION`。
  - 其他情况继续使用 `MAX_CORRECTION`。
- 目的：在保持较高 `KP` 的同时，避免直线小误差被放大成过强差速，降低直道蛇形震荡；弯道大误差时仍保留较大的修正能力。

### 回滚方式

- 删除 `STRAIGHT_ERROR_LIMIT` 和 `STRAIGHT_MAX_CORRECTION` 宏。
- 将 `total_val` 限幅恢复为统一使用 `MAX_CORRECTION`。

### 修改 2：基础速度提升到 130

- 将 `BASIC_SPEED` 从 `120` 提升到 `130`。
- 本次只修改基础速度，不联动修改 `KP_CURVE`、`KD_CURVE`、`MAX_CORRECTION` 或丢线速度，便于单独观察提速影响。
- 当前相关参数为：
  - `KP_CURVE 25`
  - `KD_CURVE 6`
  - `STRAIGHT_MAX_CORRECTION 35`
  - `MAX_CORRECTION 100`
- 预期影响：直道速度提高，但出弯和误差跳变时的过冲风险会增加，需要重点观察直线蛇形、弯道回线后的反向丢线、以及丢线恢复时机。

### 回滚方式

- 将 `BASIC_SPEED` 从 `130` 改回 `120`。

## 2026-05-28

### 修改 1：记录当前竞速调参状态

- 当前 `Lining_Car_3.0.ino` 已进入更激进的高速参数组合，本次只补充日志，不修改代码。
- 当前主要参数：
  - `FIRST_LEVEL_WEIGHT 1`
  - `SECOND_LEVEL_WEIGHT 3`
  - `BASIC_SPEED 150`
  - `RECOVER_SPEED 0`
  - `KP_CURVE 45`
  - `KD_CURVE 10`
  - `MAX_CORRECTION 100`
  - `STRAIGHT_ERROR_LIMIT FIRST_LEVEL_WEIGHT`
  - `STRAIGHT_MAX_CORRECTION 10`
  - `MAX_DERROR FIRST_LEVEL_WEIGHT`
  - `LOST_LINE_TIME_MS 10UL`
  - `ON_LINE_TIME_MS 5UL`
  - `FIRST_CORRECT_SPEED 40`
  - `SECOND_CORRECT_SPEED 240`
- 相比上一条日志，当前代码已经将基础速度继续提高到 `150`，将 `KP` 提高到 `45`，将 `KD` 设为 `10`，并将直线小误差修正限幅压低到 `10`。
- 当前逻辑保留按误差区域切换修正限幅：直线小误差区使用 `STRAIGHT_MAX_CORRECTION`，其余情况使用 `MAX_CORRECTION`。
- 当前丢线确认时间为 `10ms`，比之前更激进，目的是让高速下更早进入丢线转向恢复。

### 修改 2：记录电机输出与丢线恢复现状

- 在线状态下，左右轮最终速度仍保留最小 PWM 保护：
  - `fabs(left_speed) < 20` 时强制为 `+20` 或 `-20`。
  - `fabs(right_speed) < 20` 时强制为 `+20` 或 `-20`。
- 此前日志中提到的右轮最小 PWM 判断变量错误，在当前代码中已经修正为独立判断 `right_speed`。
- 在线状态下 `MOTORB` 输出仍经过 `RECOVER_SPEED` 偏置，但当前 `RECOVER_SPEED` 为 `0`，实际不再给右轮固定加速补偿。
- 丢线恢复速度当前为固定值 `40 / 240`，不再由 `BASIC_SPEED`、`KP_CURVE` 和传感器权重计算得到。

### 风险记录

- `BASIC_SPEED 150` 与 `SECOND_CORRECT_SPEED 240` 已接近高速运行区，电池压降、L298N 发热、电机死区和车身惯性都会更明显。
- `KP_CURVE 45` 很高，但直线区 `STRAIGHT_MAX_CORRECTION 10` 很低，实际表现会是直线很柔、非直线误差很猛，可能导致进入/离开弯道时控制强度突变。
- `LOST_LINE_TIME_MS 10UL` 适合高速抢救，但如果传感器瞬时抖动较多，可能更频繁进入丢线恢复。

### 回滚方式

- 若高速震荡或出弯不稳，优先将 `BASIC_SPEED` 回退到 `130` 或 `120`。
- 若直线修正不足，将 `STRAIGHT_MAX_CORRECTION` 从 `10` 逐步提高到 `20`、`30`。
- 若丢线恢复触发过于频繁，将 `LOST_LINE_TIME_MS` 从 `10UL` 提高到 `15UL` 或 `20UL`。
- 若弯道转向过猛，将 `SECOND_CORRECT_SPEED` 从 `240` 降到 `210` 或 `200`。

## 2026-06-02

### 修改 1：移除丢线方向记忆

- 删除 `isClockwise` 变量和对应的顺/逆时针方向记忆分支。
- 新增固定寻线差速参数：
  - `FIXED_SEARCH_LEFT_SPEED 70`
  - `FIXED_SEARCH_RIGHT_SPEED 20`
- 丢线状态下：
  - `last_error > 0` 时仍按原方向强纠偏。
  - `last_error < 0` 时仍按原方向强纠偏。
  - `last_error == 0` 时不再参考历史方向，直接使用固定差速 `70 / 20` 寻线。

### 回滚方式

- 删除 `FIXED_SEARCH_LEFT_SPEED` 和 `FIXED_SEARCH_RIGHT_SPEED`。
- 重新添加 `isClockwise` 静态变量和基于历史方向的丢线分支。

### 修改 2：最外侧传感器状态保持 10ms

- 新增 `OUTER_SENSOR_HOLD_MS 10UL`。
- 在 `get_error()` 中为最外侧传感器 `SENS_0` 和 `SENS_4` 增加状态保持：
  - 一旦最外侧传感器检测到线，记录当前 `millis()`。
  - 后续即使瞬时未检测到线，只要距离上次检测到线不超过 `10ms`，仍按该外侧传感器在线处理。
  - 中间三路 `SENS_1`、`SENS_2`、`SENS_3` 不做保持，仍使用实时读数。
- 目的：高速冲进弯道时，外侧传感器可能只短暂扫到线；保持 10ms 可以延长边缘误差信号，减少过早进入全丢线逻辑和大差速强纠偏。

### 回滚方式

- 删除 `OUTER_SENSOR_HOLD_MS`。
- 删除 `get_error()` 中的 `now`、`outerSensorLastSeen` 和 `isActive` 保持逻辑。
- 恢复为 `if (!digitalRead(sens[i])) { activeCount++; error += sensWeight[i]; }`。

### 修改 3：回滚最外侧传感器状态保持

- 已删除 `OUTER_SENSOR_HOLD_MS`。
- 已删除 `get_error()` 中的 `now`、`outerSensorLastSeen` 和 `isActive` 保持逻辑。
- `get_error()` 恢复为五路传感器全部实时读取，不再对 `SENS_0` / `SENS_4` 做 10ms 保持。

### 回滚方式

- 重新添加 `OUTER_SENSOR_HOLD_MS` 和外侧传感器保持逻辑。

### 修改 4：单独保存最后一次非零误差方向

- 新增 `last_error_direction`，取值为：
  - `1`：最后一次明确误差为正
  - `-1`：最后一次明确误差为负
  - `0`：还没有明确方向
- 仅在 `isOnline == true` 且 `error != 0` 时更新 `last_error_direction`。
- 丢线分支中：
  - 如果 `last_error > 0` 或 `last_error == 0 && last_error_direction > 0`，按正误差方向纠偏。
  - 如果 `last_error < 0` 或 `last_error == 0 && last_error_direction < 0`，按负误差方向纠偏。
  - 只有 `last_error == 0` 且 `last_error_direction == 0` 时，才使用固定差速寻线。
- 目的：避免 `last_error` 被中线或对称传感器读数更新为 0 后，丢线状态落入固定低速直行分支。

### 回滚方式

- 删除 `last_error_direction`。
- 删除在线时更新 `last_error_direction` 的逻辑。
- 丢线分支恢复为只根据 `last_error > 0`、`last_error < 0`、`last_error == 0` 判断。

### 修改 5：丢线回线后两级速度恢复

- 新增两级恢复参数：
  - `RECOVER_STAGE1_SPEED 70`
  - `RECOVER_STAGE1_TIME_MS 50UL`
  - `RECOVER_STAGE2_SPEED 90`
  - `RECOVER_STABLE_TIME_MS 500UL`
- 新增 `is_inner_only_active()`：
  - `SENS_1`、`SENS_2`、`SENS_3` 中至少一路检测到线。
  - `SENS_0` 和 `SENS_4` 都不能检测到线。
  - 满足上述条件时认为线已经回到内侧三路范围。
- 新增 `recoverStage`：
  - `0`：正常速度。
  - `1`：丢线后第一次重新检测到线，使用 `RECOVER_STAGE1_SPEED`，持续 `50ms`。
  - `2`：中速恢复阶段，使用 `RECOVER_STAGE2_SPEED`，直到连续 `500ms` 满足 `is_inner_only_active()`。
- 在线控制分支中新增 `base_speed`，根据 `recoverStage` 选择基础速度：
  - `recoverStage == 0` 使用 `BASIC_SPEED`。
  - `recoverStage == 1` 使用 `RECOVER_STAGE1_SPEED`。
  - `recoverStage == 2` 使用 `RECOVER_STAGE2_SPEED`。
- 目的：丢线后刚回线时先低速稳定车身，然后中速恢复；只有在连续 500ms 内线稳定落在内侧三路传感器范围内，才恢复正常速度，减少刚回线后再次冲出线。

### 回滚方式

- 删除 `RECOVER_STAGE1_SPEED`、`RECOVER_STAGE1_TIME_MS`、`RECOVER_STAGE2_SPEED`、`RECOVER_STABLE_TIME_MS`。
- 删除 `is_inner_only_active()`。
- 删除 `recoverStage`、`recoverStageStartTime`、`recoverStableStartTime`。
- 删除丢线后重新在线时进入恢复阶段的逻辑。
- 在线控制分支恢复为直接使用 `BASIC_SPEED + total_val` 和 `BASIC_SPEED - total_val`。

### 修改 6：恢复阶段使用独立 PID 参数

- 新增恢复阶段 1 的 PID 参数：
  - `KP_RECOVER_STAGE1 18`
  - `KD_RECOVER_STAGE1 0`
- 新增恢复阶段 2 的 PID 参数：
  - `KP_RECOVER_STAGE2 24`
  - `KD_RECOVER_STAGE2 4`
- 在线控制分支中，在计算 `total_val` 前根据 `recoverStage` 切换 `dynamic_KP` 和 `dynamic_KD`：
  - `recoverStage == 0` 使用正常 `KP_CURVE / KD_CURVE`
  - `recoverStage == 1` 使用 `KP_RECOVER_STAGE1 / KD_RECOVER_STAGE1`
  - `recoverStage == 2` 使用 `KP_RECOVER_STAGE2 / KD_RECOVER_STAGE2`
- 目的：丢线刚回线时降低修正冲击，阶段 2 中速恢复时使用比正常状态更柔和的 PID，减少回线后二次甩出。

### 回滚方式

- 删除 `KP_RECOVER_STAGE1`、`KD_RECOVER_STAGE1`、`KP_RECOVER_STAGE2`、`KD_RECOVER_STAGE2`。
- 删除在线控制分支中根据 `recoverStage` 切换 `dynamic_KP` / `dynamic_KD` 的逻辑。
- 恢复为统一使用 `KP_CURVE / KD_CURVE` 计算 `total_val`。

### 修改 7：回滚到 2026-06-05 当天最初版本

- 保留本日志中此前所有修改记录，不删除调参历史。
- 将 `Lining_Car_3.0.ino` 恢复到当天首次读取时的状态：
  - `BASIC_SPEED 110`
  - `KP_CURVE 35`
  - `KD_CURVE 8`
  - `LOST_LINE_TIME_MS 15UL`
  - `ON_LINE_TIME_MS 3UL`
  - `FIRST_CORRECT_SPEED 20`
  - `SECOND_CORRECT_SPEED 220`
  - `FIXED_SEARCH_LEFT_SPEED 70`
  - `FIXED_SEARCH_RIGHT_SPEED 20`
- 删除当天后续测试代码：
  - `delay(1500)`
  - `last_error_direction`
  - 两级恢复状态机
  - 恢复阶段独立 PID
  - `is_inner_only_active()`
- 目的：回到当天最初可复现基线，同时保留日志便于后续重新挑选方案。

### 回滚方式

- 根据上方对应修改记录，重新添加需要恢复的功能。

### 修改 8：去掉在线恢复迟滞，只保留丢线时间阈值

- 删除 `ON_LINE_TIME_MS`。
- 删除 `onLineStartTime`。
- 在线/丢线状态机改为：
  - 五路全无检测到线时，开始 `lostLineStartTime` 计时。
  - 只有连续无线超过 `LOST_LINE_TIME_MS` 后，才设置 `status = 1`，确认丢线。
  - 只要任意传感器重新检测到线，立即清零 `lostLineStartTime` 并设置 `status = 0`，不再等待在线确认时间。
- 保留短暂无线但未超过阈值时沿用 `last_error` 的逻辑。
- 目的：去掉回线迟滞，让重新看到线时立即回到在线控制；同时仍通过 `LOST_LINE_TIME_MS` 防止瞬时空窗过早进入丢线。

### 回滚方式

- 重新添加 `ON_LINE_TIME_MS`。
- 重新添加 `onLineStartTime`。
- 恢复为检测到线后需要连续在线达到 `ON_LINE_TIME_MS` 才设置 `status = 0`。

## 2026-06-08

### 修改 1：按职责拆分 `pidControl()`，电机控制提到主循环

- 将原来的单一 `pidControl()` 拆分为三个职责单一的函数，并把电机控制从控制逻辑中剥离：
  - `get_sensor_state()`：读 5 路传感器，转换为编码形式（`state |= digitalRead(sens[i]) << i`），返回 `unsigned char`。bit 为 `0` 表示该路压线。
  - `process_error(state, &error)`：**误差处理函数**。内含**状态判断**（脱线/在线判定），再计算归一化误差，返回在线状态 `bool`。
  - `pid_calc(error, isOnline, &left_speed, &right_speed)`：**纯 PID 计算器**。只接受处理好的误差和在线状态，输出左右电机真实速度。**脱线/在线状态机**（丢线计时、`status` 切换、丢线寻线分支）保留在此函数内。
  - `loop()`：依次调用 `get_sensor_state()` → `process_error()` → `pid_calc()`，并**直接在主循环中调用 `pwm_ctrl()`** 输出左右轮速度。
- 分工边界：**状态判断在 `process_error()` 里**，**状态机（计时 + 切换）在 `pid_calc()` 里**。
- PID 计算内部逻辑（`KP_CURVE` / `KD_CURVE`、丢线回正重置 `last_error`、最小 PWM 限幅 `20`、丢线 `FIRST/SECOND_CORRECT_SPEED` 寻线）与拆分前保持一致，仅做位置迁移。

### 修改 2：脱线检测改为基于传感器状态编码的历史判断

- 参考例程，把传感器识别结果编码为 `unsigned char`，并在 `process_error()` 内保存上两次状态用于判断是否冲出赛道：
  - 新增静态变量 `last_state`（上一次状态）、`prev_last_state`（上上次状态），初值均为 `0b11011`（中间压线）。
  - 新增静态标志 `is_out_of_track`。
- 脱线判断规则：
  - 当 `prev_last_state` 为 `0b01111`/`0b00111` 且 `last_state` 为 `0b01111`（连续偏到最左外侧）→ `is_out_of_track = true`。
  - 当 `prev_last_state` 为 `0b11110`/`0b11100` 且 `last_state` 为 `0b11110`（连续偏到最右外侧）→ `is_out_of_track = true`。
  - 当 `state != 0b11111`（仍有传感器压线）→ `is_out_of_track = false`。
- 全丢线（`state == 0b11111`）处理：
  - 若 `is_out_of_track` 为真，沿用 `last_state`（保持上次方向）。
  - 否则回正到 `0b11011`。
- 每轮更新历史：`prev_last_state = last_state; last_state = state;`。
- 目的：用状态编码 + 两步历史区分“真正冲出赛道”与“瞬时空窗”，冲出时保持原方向抢救，普通空窗则回正，避免误触发。

### 修改 3：补充工作区根目录 VSCode IntelliSense 配置（待手动落地）

- 现象：VSCode 工作区根为 `Arduino_project`，C/C++ 扩展只读取**工作区根目录**的 `c_cpp_properties.json`，不会套用 `Lining_Car_3.0/.vscode/settings.json`，导致 Arduino 库函数报红。
- 计划新增 `Arduino_project/.vscode/c_cpp_properties.json`，包含：
  - `includePath` / `browse.path`：Arduino 核心库、variants、libraries 路径。
  - `forcedInclude`：强制包含 `Arduino.h`。
  - `defines`：`ARDUINO=10819`、`ARDUINO_AVR_UNO`、`ARDUINO_ARCH_AVR`、`__AVR_ATmega328P__`、`F_CPU=16000000L`。
  - `compilerPath`：`avr-g++.exe`（7.3.0-atmel3.6.1-arduino7）。
- 备选方案：在 VSCode 中**单独打开 `Lining_Car_3.0` 子文件夹**，复用其已有的 `settings.json`，无需新增文件。
- 状态：写入工作区根 `.vscode` 被自动模式安全分类器拦截，需用户手动落地或单独打开子文件夹。

### 回滚方式

- 回滚函数拆分：将 `get_sensor_state()` / `process_error()` / `pid_calc()` 合并回单一 `pidControl()`，并把 `pwm_ctrl()` 调用移回该函数内，`loop()` 恢复为只调用 `pidControl()`。
- 回滚脱线状态编码：删除 `last_state` / `prev_last_state` / `is_out_of_track`，`process_error()` 恢复为仅按 `activeCount > 0` 判断在线，不做历史编码脱线判定。
- 回滚 VSCode 配置：删除 `Arduino_project/.vscode/c_cpp_properties.json`。

### 修改 4：误差计算、丢线机制、delay 全面对齐例程（Lining_Car_4.0）

- **误差计算改为 switch 直接赋值**：删除 `sensWeight[]` 加权求和归一化，改为在 `process_error()` 中用 `switch (state)` 对编码直接赋 `error`。
  - 映射（左负右正、由外到内 |error| 递减）：`0b01111→-d`、`0b00111→-c`、`0b10111→-b`、`0b10011→-a`、`0b11011→0`、`0b11001→a`、`0b11101→b`、`0b11100→c`、`0b11110→d`、`default→0`。
  - 误差梯度沿用 3.0 权重体系派生（非例程的 2.3/5.5/9.5/10.3）：新增 `ERROR_A=FIRST_LEVEL_WEIGHT(1)`、`ERROR_B=FIRST_LEVEL_WEIGHT*2(2)`、`ERROR_C=SECOND_LEVEL_WEIGHT(3)`、`ERROR_D=SECOND_LEVEL_WEIGHT*2(6)`，满足 a<b<c<d。
- **`process_error()` 返回值改为 `is_out_of_track`**（不再返回 isOnline）。全丢线 `0b11111` 时：若 `is_out_of_track` 为真则 `state = last_state` 沿用上次编码再进 switch，否则回正 `0b11011`（error=0）。
- **去掉丢线时间阈值机制**：删除 `LOST_LINE_TIME_MS`、`lostLineStartTime`、`millis()`、`status`、`last_status`。`pid_calc()` 直接用 `is_out_of_track` 分支：false→正常 PID，true→寻线。
- **去掉 `last_error` / `last_status`**：丢线寻线方向改为用**上一次传感器状态编码 `last_state`** 判断（与例程一致）。`last_state` 为 `0b01111`→原本偏左、`0b11110`→原本偏右，决定左右轮差速；其余兜底用 `FIXED_SEARCH` 固定差速。
  - `last_state` / `prev_last_state` / `is_out_of_track` 提为**文件级全局**（对应例程 `last_temp` / `prev_last_temp`），使 `pid_calc()` 可直接读取判方向。
- **D 项保留**：`pid_calc()` 内新增 `static double previous_error` 仅用于 D 项（`error - previous_error`），维持 `KD_CURVE` 作用；此变量是纯 PID 历史值，不属于被删除的丢线状态机。寻线分支不更新它。
- **delay 机制对齐例程**：新增全局 `T` / `G` 标志，在 `process_error()` 中按 state 设置（最外侧 `0b01111`/`0b11110`→`T=0`；次外侧 `0b00111`/`0b11100`→`G=0`）。`loop()` 中电机输出后执行 `if(T==0)delay(11.9); if(G==0)delay(3); delay(5);`。
- 说明：经审查（PASS），代码自洽、不引用任何已删除变量；寻线分支已精简（去掉永不可达的 `0b00111`/`0b11100` 判断，因冲出赛道只可能从最外侧编码触发）。

### 回滚方式（修改 4）

- 恢复 `sensWeight[]` 加权求和归一化的 `get_error()` 误差计算，删除 `ERROR_A/B/C/D` 与 switch 赋值。
- `process_error()` 恢复返回 isOnline；重新加入 `LOST_LINE_TIME_MS`、`lostLineStartTime`、`status`/`last_status` 时间阈值状态机。
- 寻线方向恢复为基于 `last_error` 符号判断；删除全局 `last_state`/`prev_last_state` 提升（或恢复为局部 static）。
- 删除 `previous_error` 的 D 项（如需退化为纯 P）。
- 删除全局 `T`/`G` 与 `loop()` 中的 `delay(11.9)`/`delay(3)`/`delay(5)`。

### 修改 5：PID 计算器改为纯计算式（去状态机），新增动态基速 m

- **去掉 `pid_calc()` 的状态机与寻线分支**：删除 `is_out_of_track` 入参、删除 `else` 寻线分支及 `FIRST_CORRECT_SPEED` / `SECOND_CORRECT_SPEED` / `FIXED_SEARCH_*` 的使用。`pid_calc(error, &left, &right)` 现在**完全依据 `error`** 计算左右轮速度（PD），与例程 `pid()` + `trac_run()` 机制一致。
- **丢线方向由 error 承载**：丢线/冲出赛道时的回拉方向，已由 `process_error()` 中 `state = last_state`（沿用上次编码）→ switch 赋出带符号的 `error` 来体现，PID 据此自然产生回拉差速，无需独立寻线状态机。
- **`process_error()` 返回值改为 void**：不再返回 `is_out_of_track`（全局变量仍保留，供丢线编码沿用判断）。
- **保持 PD（不加 I 项）**：`total_val = KP_CURVE * error + KD_CURVE * (error - previous_error)`，`previous_error` 为 `static`，仅用于 D 项。
- **新增动态基速 `m`（对应例程 m）**：在 `process_error()` 的 switch 里随 `error` 一起设置全局 `m`。
  - `M_CENTER 11`（`0b11011` 居中，直道最快）、`M_INNER 10`（次内 `0b10011`/`0b11001`）、`M_OUTER 9`（其余偏外）。
  - `pid_calc()` 中基速改为 `(BASIC_SPEED + m) ± total_val`：居中(直道)基速高、偏外(弯道)基速低。
- **不使用使能位 `p`**：例程的 `p`（整体使能/缩放）机制不引入。
- **保留电机死区钳位**：`fabs(speed) < 20` 时拉到 `±20`；最终输出由 `pwm_ctrl()` 内 `constrain(-255,255)` 限幅。

### 回滚方式（修改 5）

- 恢复 `pid_calc()` 的 `is_out_of_track` 入参与 `else` 寻线分支（按 `last_state` 编码判方向，用 `FIRST/SECOND_CORRECT_SPEED`）。
- `process_error()` 恢复返回 `is_out_of_track`。
- 删除 `m` / `M_CENTER` / `M_INNER` / `M_OUTER`，基速恢复为纯 `BASIC_SPEED`。

### 修改 6：转向延时时间封装为宏

- 将 `loop()` 中 `delay()` 的具体延时时间字面量封装为命名规范的宏，集中到文件顶部参数区，便于统一调参：
  - `OUTER_TURN_DELAY_MS 10`：最外侧编码命中（`T == 0`）时的额外转向延时。
  - `INNER_TURN_DELAY_MS 5`：次外侧编码命中（`G == 0`）时的额外转向延时。
- `loop()` 中改为 `if (T == 0) delay(OUTER_TURN_DELAY_MS);` / `if (G == 0) delay(INNER_TURN_DELAY_MS);`。
- 延时分级暂定为 5 / 10（次外侧 5ms、最外侧 10ms）。
- `T` / `G` 仍为运行时状态标志变量（每帧随 state 在 `process_error()` 中赋值），不做成宏。

### 回滚方式（修改 6）

- 删除 `OUTER_TURN_DELAY_MS` / `INNER_TURN_DELAY_MS` 宏，`loop()` 中恢复为 `delay(10)` / `delay(5)` 字面量。

## 2026-06-09

### 修改 1：分离真实外侧状态与丢线保持状态

- 新增两个虚拟丢线状态：
  - `STATE_LOST_LEFT`
  - `STATE_LOST_RIGHT`
- 真实最外侧传感器编码仍保留原含义：
  - `0b01111`：真实左外侧压线
  - `0b11110`：真实右外侧压线
- 全丢线 `0b11111` 且 `is_out_of_track == true` 时：
  - 若上次状态属于左侧方向，改写为 `STATE_LOST_LEFT`。
  - 若上次状态属于右侧方向，改写为 `STATE_LOST_RIGHT`。
  - 连续丢线时 `last_state` 会继续保存虚拟丢线状态，从而保持回拉方向。
- `switch (state)` 中新增虚拟丢线状态对应误差：
  - `STATE_LOST_LEFT -> -ERROR_D`
  - `STATE_LOST_RIGHT -> ERROR_D`
- 新增 `is_left_state()` / `is_right_state()`，统一判断真实边缘状态和虚拟丢线状态的方向。
- `T/G` 延时标志仍只对真实外侧/次外侧编码置位，不对虚拟丢线状态触发额外延时。
- 目的：把“真实外侧传感器压线”和“已经全丢线但沿用方向”从编码上区分开，避免两种状态共用同一个外侧编码，同时保留连续丢线时方向保持能力。

### 回滚方式

- 删除 `STATE_LOST_LEFT` / `STATE_LOST_RIGHT`。
- 删除 `is_left_state()` / `is_right_state()`。
- 删除 `switch` 中的虚拟丢线状态分支。
- 全丢线时恢复为 `state = last_state`。

### 修改 2：丢线状态使用独立误差与动态基速参数

- 新增虚拟丢线状态专用误差宏：
  - `ERROR_E`
- 新增虚拟丢线状态专用动态基速宏：
  - `M_LOST`
- 当前默认值保持行为不变：
  - `ERROR_E` 默认等于 `ERROR_D`
  - `M_LOST` 默认等于 `M_OUTER`
- `switch (state)` 中将虚拟丢线状态改为使用独立参数：
  - `STATE_LOST_LEFT -> -ERROR_E, M_LOST`
  - `STATE_LOST_RIGHT -> ERROR_E, M_LOST`
- 目的：把“真实最外侧传感器压线”和“全丢线后的方向保持”在参数上彻底分开。后续可以单独增大/减小丢线回拉强度或降低丢线时基速，而不影响真实外侧传感器刚压线时的控制。

### 回滚方式

- 删除 `ERROR_E` 与 `M_LOST` 宏。
- 将 `STATE_LOST_LEFT` / `STATE_LOST_RIGHT` 的 `switch` 分支恢复为使用 `ERROR_D` 与 `M_OUTER`。

### 修改 3：次外侧转向延时降为 0ms

- 将 `INNER_TURN_DELAY_MS` 调整为 `0`。
- 当前转向延时参数为：
  - `OUTER_TURN_DELAY_MS 15`
  - `INNER_TURN_DELAY_MS 0`
- 作用对象：
  - `0b00111`：左侧次外侧压线
  - `0b11100`：右侧次外侧压线
- 目的：直道高速冲向弯道时，次外侧状态通常出现在最外侧状态之前。取消次外侧阻塞延时，可以提高进入弯道阶段的采样频率，减少程序错过真实最外侧 `0b01111` / `0b11110` 的概率，从而让后续全丢线判断更快触发。
- 保留最外侧 `OUTER_TURN_DELAY_MS 15`，用于在已经明确到达最外侧后继续给车留出转向保持时间。

### 回滚方式

- 将 `INNER_TURN_DELAY_MS` 从 `0` 恢复为调整前的值。

## 2026-06-10

### 修改 1：同步记录当前 5.0 参数与丢线判定现状

- 本次只读取当前 `Lining_Car_5.0.ino` 并补充日志，不修改控制代码。
- 当前误差参数为：
  - `ERROR_A 2`
  - `ERROR_B 4`
  - `ERROR_C 5`
  - `ERROR_D 6.8`
  - `ERROR_E 6.3`
- 当前速度与 PD 参数为：
  - `BASIC_SPEED 120`
  - `KP_CURVE 15`
  - `KD_CURVE 25`
- 当前转向延时参数为：
  - `OUTER_TURN_DELAY_MS 10`
  - `INNER_TURN_DELAY_MS 0`
  - `BASIC_DELAY_MS 0`
- 当前动态基速参数为：
  - `M_CENTER 10`
  - `M_INNER 0`
  - `M_OUTER 0`
  - `M_LOST 0`
- 丢线判定条件已进一步放宽：
  - 左侧：`prev_last_state` 为 `0b01111` / `0b00111` / `0b10111`，且 `last_state` 为 `0b01111` / `0b00111` 时，判定 `is_out_of_track = true`。
  - 右侧：`prev_last_state` 为 `0b11110` / `0b11100` / `0b11101`，且 `last_state` 为 `0b11110` / `0b11100` 时，判定 `is_out_of_track = true`。
- 当前虚拟丢线状态已经使用独立参数：
  - `STATE_LOST_LEFT -> -ERROR_E, M_LOST`
  - `STATE_LOST_RIGHT -> ERROR_E, M_LOST`

### 影响记录

- `INNER_TURN_DELAY_MS 0` 与更宽的丢线判定一起，目标是减少直道冲弯时漏采最外侧状态导致的丢线触发慢。
- `KD_CURVE 25` 明显偏高，出弯回直道时误差跳变会放大 D 项，存在直道震荡和反向过冲风险。
- `BASIC_SPEED 120` 与 `M_CENTER 10` 叠加后，居中直道实际基础速度为 `130`，出弯回中时会有速度跃迁。
- `ERROR_E 6.3` 小于 `ERROR_D 6.8`，表示丢线保持状态的回拉误差略小于真实最外侧压线状态。

### 回滚方式

- 按需要将参数恢复到上一条日志记录值。
- 若需要回滚丢线判定放宽，将 `last_state` 条件恢复为只接受真实最外侧 `0b01111` / `0b11110`。

### 修改 2：新增左右连续跳变防震荡模式

- 基于当前 `Lining_Car_5.0` 新建 `Lining_Car_6.0`，沿用 5.0 的编码丢线逻辑和 PD 结构。
- 新增左右跳变检测参数：
  - `OSC_DETECT_WINDOW_MS 120UL`
  - `OSC_HOLD_MS 300UL`
- 新增防震荡模式参数：
  - `OSC_BASE_SPEED 90`
  - `OSC_KP 10`
  - `OSC_KD 5`
- 新增全局状态：
  - `last_osc_side`
  - `osc_flip_count`
  - `last_osc_flip_time`
  - `osc_until_time`
- 新增辅助函数：
  - `get_state_side(state)`：将当前编码映射为左偏 `-1`、右偏 `1`、居中/无效 `0`
  - `update_oscillation_detector(state)`：统计短时间内左右翻转次数
  - `is_oscillation_mode()`：判断当前是否处于防震荡模式
- 左偏状态包含：
  - `0b01111 / 0b00111 / 0b10111 / 0b10011 / STATE_LOST_LEFT`
- 右偏状态包含：
  - `0b11110 / 0b11100 / 0b11101 / 0b11001 / STATE_LOST_RIGHT`
- 判定规则：
  - 在 `120ms` 内连续出现两次左右方向翻转，即认为发生左右连续跳变。
  - 一旦触发，进入 `300ms` 防震荡模式。
  - 若防震荡期间仍继续跳变，重新刷新 `osc_until_time`。
- `process_error()` 在完成编码到误差的映射后调用 `update_oscillation_detector(state)`，不改变原有丢线/在线编码判断。
- `pid_calc()` 中新增动态参数切换：
  - 正常模式：使用 `BASIC_SPEED / KP_CURVE / KD_CURVE`
  - 防震荡模式：使用 `OSC_BASE_SPEED / OSC_KP / OSC_KD`
- 目的：当出弯回直道或高速直道上出现左右来回甩动时，自动短时降基础速度并减小 PD 强度，避免蛇形继续放大；稳定后自动恢复正常参数。

### 回滚方式

- 删除 `OSC_DETECT_WINDOW_MS`、`OSC_HOLD_MS`、`OSC_BASE_SPEED`、`OSC_KP`、`OSC_KD`。
- 删除 `last_osc_side`、`osc_flip_count`、`last_osc_flip_time`、`osc_until_time`。
- 删除 `get_state_side()`、`update_oscillation_detector()`、`is_oscillation_mode()`。
- 删除 `process_error()` 中对 `update_oscillation_detector(state)` 的调用。
- 将 `pid_calc()` 恢复为统一使用 `BASIC_SPEED / KP_CURVE / KD_CURVE`。
