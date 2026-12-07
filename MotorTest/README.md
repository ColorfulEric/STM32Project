# STM32F103C8T6 寄存器版工程模板（Keil MDK 5.43a）

> 这是一个**已经配好、打开就能编译**的 Keil 工程，用来解决“第一次建 STM32 工程无从下手”的问题。
> 芯片：STM32F103C8T6（蓝色最小系统板）｜LED：PC13｜编程方式：寄存器 + CMSIS（不依赖标准库/HAL）

---

## 一、这台电脑的 Keil 环境（已确认）

| 项目 | 实际情况 |
| --- | --- |
| Keil 版本 | MDK 5.43a（`D:\Keil5\Core\UV4\UV4.exe`，桌面快捷方式指向它） |
| 器件包目录 | `D:\Keil5\Pack` |
| 已安装器件包 | `Keil.STM32F1xx_DFP 2.4.1`（只装了 STM32F1 系列） |
| 编译器 | ARM Compiler 6.24（AC6 / armclang），**没有 AC5** |
| 许可证 | MDK-Lite 免费版：代码上限 32KB，学习阶段够用，不需要破解 |

> 注意：因为只装了 STM32F1 的器件包，**目前只能建 STM32F1 系列工程**。
> 以后要用 F4/G0/H7 等，需要先装对应器件包（见文末“扩展”）。

---

## 二、最快上手：直接用本工程（3 步）

1. **打开工程**：双击 `STM32F103C8T6_Blink.uvprojx`
   （或先打开 Keil → `Project → Open Project` → 选这个文件）
2. **编译**：按 `F7`（或菜单 `Project → Build Target`）
   底部 `Build Output` 应显示：`0 Error(s), 0 Warning(s)`，并生成 `Objects\STM32F103C8_Blink.hex`
3. **下载**：接好 ST-Link，按 `F8`（菜单 `Flash → Download`）

### 第一次下载前，必须配置调试器（只配一次，会存进工程）

1. 点魔术棒图标 `Options for Target`（或 `Alt+F7`）
2. 切到 **Debug** 标签页：
   - 右上角 `Use:` 下拉框选 **ST-Link Debugger**
   - 点旁边的 `Settings`：
     - `Port` 选 **SW**（不要选 JTAG）
     - `Max Clock` 一般 1MHz～4MHz，连不上就调低
     - 左边 `SW Device` 里应能看到芯片 IDCODE（如 `0x1BA01477`），说明连上了
     - 切到 **Flash Download** 标签页：勾选 **Reset and Run**（下载完自动运行）；如果 `Programming Algorithm` 列表是空的，点 `Add`，选 **STM32F10x_128**，确定
3. 切到 **Utilities** 标签页：确认勾的是 `Use Target Driver for Flash Programming`，下拉框同样是 **ST-Link Debugger**
4. 一路 `OK` 保存

### 调试（单步、看变量、看寄存器）

1. 按 `Ctrl+F5`（或菜单 `Debug → Start/Stop Debug Session`）进入调试
2. 常用操作：
   - `F5` 全速运行 / `F6` 停止
   - `F10` 单步跳过（Step Over） / `F11` 单步进入（Step Into）
   - `Ctrl+F10` 运行到光标处
   - 在代码行号左边点一下 = 设断点
   - `View → Watch Windows → Watch 1` 添加变量观察
   - `Peripherals → System Viewer → GPIO` 看寄存器实时变化（很适合学寄存器）
3. 再按 `Ctrl+F5` 退出调试

> 接线提醒（蓝色最小系统板 + ST-Link V2）：
> `3.3V→3.3`、`GND→GND`、`SWDIO→DIO`、`SWCLK→CLK`。
> **不要接 5V 到 3.3V**；板子若用 USB 单独供电，ST-Link 的 3.3V 可以不接（只接 GND/SWDIO/SWCLK）。
>
> **建议再接一根 `RST → RES`**（ST-Link 的 RST 接板子的 RES 引脚）。
> 只接 4 根线时，Keil 下载后只能靠“软件复位”让新程序运行，部分兼容芯片做不到，
> 表现为：下载显示成功、但程序不跑，**手动按一下板子复位键才运行**。接上 RST 就能自动复位运行。

---

## 三、从零手动新建一个工程（学会流程，不依赖模板）

> 模板只是“抄近路”。真正要掌握的是下面这套流程，以后换芯片、加文件都靠它。

### 1. 新建工程

1. `Project → New uVision Project...`
2. 选一个**纯英文路径**的文件夹（Keil 对中文/空格路径容易出问题），例如 `D:\STM32\Project\Blink`，文件名如 `Blink`
3. 弹出 `Select Device for Target`：左边展开 `STMicroelectronics → STM32F1 Series → STM32F103 → STM32F103C8`，点 `OK`
   - 如果这里**看不到芯片**，说明器件包没装好；去 `D:\Keil5\Pack\Keil\STM32F1xx_DFP` 确认版本目录存在，或用 Pack Installer 安装
4. 弹出 `Manage Run-Time Environment`（RTE 窗口）：
   - 勾选 `CMSIS → CORE`
   - 勾选 `Device → Startup`
   - 点 `OK`（此时 Keil 会自动把启动文件、system 文件加入工程）

### 2. 添加自己的源文件

1. 在工程窗口的 `Target 1` 上右键 → `Add New Item to Group 'Source Group 1'`
2. 选 `C File (.c)`，命名 `main.c`，点 `Add`
3. 写代码（可参考本工程 `User\main.c`，寄存器闪灯只需 3 步：开时钟、配模式、写电平）

### 3. 配置工程选项（`Alt+F7`）

| 标签页 | 要设置的内容 |
| --- | --- |
| Target | `Xtal` 填 8.0（外部晶振 MHz，仅仿真用）；勾 `Create HEX File` |
| C/C++ | `Define` 填 `STM32F10X_MD`（F103C8 属于中容量）；`Include Paths` 加上你的头文件目录 |
| Debug | 选 `ST-Link Debugger` → Settings → Port 选 SW（见上一节） |
| Utilities | 用 ST-Link 下载 |

### 4. 编译、下载、调试

`F7` 编译 → `F8` 下载 → `Ctrl+F5` 调试。

---

## 四、本工程目录结构

```
STM32F103C8T6_Blink\
├─ STM32F103C8T6_Blink.uvprojx   ← Keil 工程文件（双击打开）
├─ User\
│  ├─ main.c                     ← 主程序：PC13 闪灯
│  └─ stm32f10x_it.c             ← 中断服务函数（HardFault、SysTick 等）
├─ Libraries\
│  ├─ CMSIS\                     ← 内核头文件(core_cm3.h)、stm32f10x.h、system_stm32f10x.c
│  └─ Startup\startup_stm32f10x_md.s   ← 启动文件（中容量，负责跳转到 main）
├─ Objects\                      ← 编译输出（.axf / .hex / .map）
├─ RTE\                          ← Keil 自动生成的调试配置
└─ DebugConfig\
```

> 关键知识点：
> - **启动文件** 决定用哪个容量型号：C8T6 用 `startup_stm32f10x_md.s`（md = medium density）
> - **宏 `STM32F10X_MD`** 必须和启动文件对应，否则头文件会报错
> - `system_stm32f10x.c` 里的 `SystemInit()` 负责把时钟配到 72MHz，启动文件会自动调用它

---

## 五、常见问题（新手 90% 会遇到的）

**1. 编译报 `Target uses ARM-Compiler 'Default Compiler Version 5' which is not available`**
→ 你电脑只装了 AC6。`Options for Target → Target → ARM Compiler` 选 `Use default compiler version 6`。

**2. 下载报 `No ST-LINK detected` / `Cannot access target`**
→ 依次检查：ST-Link 驱动没装（管理员运行 `D:\Keil5\Core\ARM\STLink\USBDriver\stlink_winusb_install.bat`）；杜邦线接错；板子没供电；SWD 线太长；把 Max Clock 降到 1MHz；Keil 的 Debug 设置里 Port 选了 JTAG 而不是 SW。

**3. 下载报 `Flash Download failed - Target DLL has been cancelled`**
→ `Options for Target → Debug → Settings → Flash Download` 里算法没加：点 `Add` 选 `STM32F10x_128`。

**4. 程序下载成功但 LED 不闪**
→ 先**按一下板子的复位键**（这是最常见的“假故障”，原因见下面第 7 条）。
→ 还不行再确认：`Reset and Run` 是否勾选；板子 LED 是否真接 PC13（部分是 PB12/PA8）；
   用调试器看 `GPIOC->ODR` 是否在变（在变就说明程序正常，是 LED 硬件问题）；
   实在找不到 LED 引脚，用 `Tools\find_led_main.c` 扫描。

**7. 下载显示成功、但必须按复位键程序才运行**
→ 原因：你只接了 4 根线（3.3V/GND/SWDIO/SWCLK），**没接 RST**。
   Keil 下载后想用“软件复位”（SYSRESETREQ）让芯片重新运行，但部分兼容芯片/ST-Link 支持不好，
   于是芯片还停在原状态，按硬件复位键后才会从 Flash 重新取向量、执行新程序。
→ 解决：把 ST-Link 的 **RST 接到板子的 RES**；或者每次下载后按一下复位键（也完全能用）。

**5. 提示代码超过 32KB / `L6220E`**
→ MDK-Lite 限制 32KB，正常学习程序远小于此。若真超了再考虑换许可证或换 IDE（如 STM32CubeIDE 免费无限）。

**6. 中文路径导致奇怪错误**
→ 工程路径、用户名路径尽量纯英文。本工程位于 `C:\Users\13714\Documents\...`，没有中文，可以直接用。

---

## 六、下一步可以练什么

1. **GPIO 输入**：按键控制 LED（配置 `GPIOx->CRL/CRH` 为上拉/下拉输入，读 `GPIOx->IDR`）
2. **精确延时**：用 SysTick 或 TIM 定时器替代 `Delay()` 软延时
3. **串口 printf**：USART1 + 重定向 `fputc`，在串口助手看输出（调参神器）
4. **外部中断**：EXTI + NVIC，按键中断点灯
5. **标准外设库**：其实 **器件包里已经带了标准库**，位置：
   `D:\Keil5\Pack\Keil\STM32F1xx_DFP\2.4.1\Device\StdPeriph_Driver`
   想用标准库时，把这几个文件夹复制进工程，并在 C/C++ 里加宏 `USE_STDPERIPH_DRIVER` 和对应 Include 路径即可。
6. **STM32CubeMX + HAL**：以后做复杂项目更省事，但建议先寄存器打基础。

---

## 七、扩展：换别的 STM32 型号

1. 打开 Keil → `Pack Installer`（工具栏绿色小盒子图标）
2. 搜 `STM32F4` / `STM32G0` 等 → 点 `Install`
3. 新工程在选器件时就能选到对应型号了

---

*本工程已在 MDK 5.43a + ARM Compiler 6.24 下实际编译验证：0 Error / 0 Warning，生成 hex。*
