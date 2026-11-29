# Android CPU 采样与优化记录

日期：2026-11-11。设备：AYN Thor（kalama），Android 13，root。
目标：比赛暂停、密集撞车场景尽量达到 60 FPS。尚未验证稳定 60 FPS。

## 采样方式

使用 NDK 29 simpleperf，进程级 cpu-cycles，500 Hz，调用栈采样，每次 15–25 秒。
使用每次安装对应的未剥离 SO 和安装路径构造 symfs，避免用下一版二进制解释上一版地址。
原始数据、日志、截图和匹配符号在项目根目录上一级的 work/ 下；这些文件不纳入源码。

FPS 是已完成的 Plume presentation 数；CPU 游戏/渲染显示各自线程的 CPU 时间，
两者可能并行，不能直接相加为总帧时间。GPU 时间来自已有 GPU timestamp。
截图读数是短时间窗口，不能当成整个采样区间的平均值。

## 已保存数据

| 数据 | 场景 | 截图 FPS | CPU 游戏 ms | CPU 渲染 ms | GPU ms |
| --- | --- | ---: | ---: | ---: | ---: |
| br-pause-baseline | 优化前，比赛暂停 | 51.4 | 14.69 | 8.70 | 5.58 |
| br-opt1-paused | 第一轮，比赛暂停 | 57.7 | 9.65 | 6.67 | 4.86 |
| br-lowfps | 第一轮，用户指出的密集车辆低帧暂停场景 | 40.9 | 13.17 | 11.94 | 5.98 |

前两次停车位置不同，不能把读数差全部归因于优化。
br-opt1-pause（没有 d）混入选赛道菜单，不能作为暂停对比数据。

## 第一轮（已在设备上运行和采样）

- SharedWords 默认零块改为无 shared_ptr 的静态只读数组；仅写入时分配，保留写时复制。
  避免跨游戏线程、渲染线程反复争用全局零块引用计数。
- EncodeFate 每绘制调用的原子诊断计数改为线程局部普通计数。

基线原子加约占采样 CPU 周期的 11%；第一轮活跃比赛采样下降至约 2.7%。
这是 CPU 周期占比变化，场景不同，不能直接换算为 FPS 增幅。
SharedWords 零值、共享、写时复制、自赋值及并发生命周期测试通过。

## 第二轮（已编译、安装并完成暂停及行驶采样）

- ARM NEON 一次比较并复制四个大端寄存器分量，保持仅发生变化才写入。
- ARM NEON 顶点端序转换、四分量异常值检查。保留原来的逐字有界 guest 内存读取。
- 四种端序和不足四分量共 500 万例、随机浮点及 NaN/Inf/阈值边界共 20 万例通过。
- 寄存器复制 16 万组非对齐、变化/不变、边界测试通过。
  单独复制循环约 34.36 ms → 28.65 ms；这是微基准，不能当作游戏整体提升。

第二轮 APK SHA256：7CA2D43493045E045AAD5628ED1EF20CF8AD563CA9D0C33D5399BF13B69593E9。
对应符号：work/opt2-symbols。源码构建使用 -O3 -DNDEBUG。

用户反馈模型和画面未见异常，但暂停提升较明显，行驶和撞车仍然低帧。
br-opt2-paused：20 秒，15353 样本，无丢样。采样前暂停截图 55.9 FPS，
CPU 游戏 11.86 ms、CPU 渲染 7.91 ms、GPU 5.12 ms。
br-opt2-racing：30 秒，26434 样本，无丢样。结束截图为行驶撞车画面，
38.8 FPS、CPU 游戏 14.53 ms、CPU 渲染 11.03 ms、GPU 6.22 ms。
这些截图不代表整个采样区间的均值，也没有完全相同的优化前路线作因果对照。
第二轮没有证明稳定 60 FPS，不能按微基准结果宣称比赛已经优化成功。

行驶数据按线程汇总的全进程 CPU 周期占比：

| 线程 | CPU 周期占比 |
| --- | ---: |
| 游戏主线程 Thread-4 | 33.20% |
| plume present | 31.25% |
| plume worker 合计 | 16.62% |
| Audio Worker | 14.29% |

不同核频率及并行工作使这些占比不能直接换算为墙钟 ms 或 CPU 利用率。
调用链包含子函数时（inclusive），PublishDrawSnapshot 占游戏主线程周期的 23.23%，
即全进程周期的 7.71%；“CPU 游戏”还包含移植层绘制快照生成，不能全算碰撞物理。
渲染 worker 的 UnpackVertices 调用链占其自身周期 51.84%，CheckMeshCache 占 27.92%。
present 线程的 BindGuestTextures 调用链占自身 14.02%，UnpackVertices 占 10.08%。
包含子函数的占比可能重叠，不能逐项相加。

第二轮行驶中 AllocateCacheRegion 只有约 0.23% 的全进程周期，
因此第一轮特定暂停场景的分配器热点不能当成行驶掉帧的首要原因。
应优先研究绘制快照重复复制/引用计数、动态顶点转换，以及帧末等待的安排。
音频线程也有明显成本，但独立于主线程；还需证明关键路径关联，不能据此直接关掉音频。

重负载日志例：22:26:52.764 的 79 帧窗口，record 13884 us、
present 232 us、帧末 fence 9736 us，GPU busy 6098 us。
record 与帧末 fence 在该实现上串行，尚未计入批次准备就已约 23.9 ms，
超过 60 FPS 的 16.67 ms 预算。这里可相加的是同一线程顺序执行的阶段，
不是把面板上的 CPU 游戏与 CPU 渲染直接相加。
GPU busy 与 fence 等待不是同一指标；后者还涉及队列和提交完成时机。

用户要求暂停后仅分析已有数据，本轮分析后保留设备现场，没有继续切换设置或重启。

## 第三轮（2026-11-11，已安装并完成行驶采样）

第二轮复核发现：常用 PullDeviceConstants → CopyDeviceDwordsChanged 路径在 ARM 上
仍落入标量循环，上一轮 CopyBeRegisterChanged 的向量化仅用于备用寄存器掩码路径。
第三轮把同样的四字 NEON 比较及仅变化时写入接入常用路径，保留末尾不足四字的处理。

索引绘制内新增线程局部直接映射表，记录 source_vertex → 已解包输出顶点。
重复源索引直接复制同一绘制内的输出；跨绘制重新开始，完整 32 位索引参与校验，
冲突仅导致重新解包。手动实例化的寄存器输入也由同一 source_vertex 重置，故仍按
完整索引区分实例。read_lo/read_hi 的极值已由第一次解码覆盖；fetched 计数保持一致。
没有跨帧省略顶点哈希、范围校验或 GPU 资源生命周期保护。
XERENGE_NO_VERTEX_REUSE 可关闭复用，用于回退及对比。

SharedWords 的 AssignFresh/AssignShared 改用 make_shared_for_overwrite，
随后完整 memcpy 覆盖，省去 4 KB 块分配后的多余清零；默认零值和写时复制路径不变。

设备原生测试：204.8 万个输出顶点与参考解码一致，覆盖跨绘制失效、哈希冲突、
完整索引、实例化输入和 fetched 计数；共享块并发生命周期及复制测试通过。
这是正确性测试，不是实际游戏帧率结果。

第三轮 APK SHA256：1E6784F681E0A827AFA7269B9633BE815033EBBD17A6D49D6C1786FD24435DA3。
对应符号：work/opt3-symbols。第二轮包已保留 work/火爆狂飙复仇-第二轮.apk。
USB 一度离线，恢复后以 push + pm install -r 成功覆盖安装并启动。

br-opt3-racing：30 秒，29826 样本，无丢样，约 1142.4 亿 CPU cycles。
结束截图为 58.8 FPS、CPU 游戏 10.23 ms、CPU 渲染 7.93 ms、GPU 4.86 ms。
结束位置负载较轻，不是同场景对照，也不代表整个采样区间的平均帧率。
22:45:14 的 82 帧窗口仍约 41 FPS：record 12.899 ms、fence 9.730 ms、
GPU busy 6.053 ms。尚未达到密集撞车稳定 60 FPS。
UnpackVertices 自身采样占全进程周期：worker 7.28%、present 2.57%；
PublishDrawSnapshot 2.26%、BindGuestTextures 2.41%。不能由不同场景占比直接计算收益。

## 第四轮：Vulkan 提交等待正确性修正

发现 Plume 提交对所有信号量只提供一个 COLOR_ATTACHMENT_OUTPUT 阶段掩码，
而 Android 呈现可能先复制交换链图像。改为每个等待信号量提供 ALL_COMMANDS 掩码，
覆盖首次传输和布局操作，数组存活至 vkQueueSubmit 返回。
通过构建时生成源码接入，独立 Plume checkout 保持原样；源契约变化时配置明确失败。
脚本正常转换及拒绝重复转换检查通过，Android 后端实际编译了生成文件。
此项属于同步正确性修复，尚无证据证明带来帧率提升或解决异步呈现历史黑帧。
异步呈现仍保持原设置，未默认开启；实际行驶效果需设备复测。

## 第一轮低帧采样补充

br-lowfps：25 秒，19805 个采样，无丢样，约 803.8 亿 CPU cycles。

- 顶点解包 UnpackVertices：worker 8.28%，present 2.62%。
- CheckMeshCache：worker 3.48%，present 1.68%。
- BindGuestTextures：2.93%。
- AllocateCacheRegion：2.65%，主要落在重叠区域扫描的 mesh_cache_ 查找。
- 顶点数据哈希：worker 2.50%，present 1.33%。

日志中每帧编码约 13–14 ms，帧末交换链/GPU fence 等待约 9–10 ms，GPU busy 约 6 ms。
仍需检查缓存扫描与提交同步。已有异步 present 路径注明偶发黑帧，未直接开启。
不能通过删除顶点哈希或资源生命周期检查来换取表面帧率。

## 未采用的实验

将游戏线程固定至 prime 核、或将游戏/渲染线程拆到指定大核均使 FPS 降低。
已恢复两条线程的原始 ff affinity，未修改 governor，不将绑核方案写入应用。

## 安装与回退

保留 applicationId com.xerenge.burnout.korea 以覆盖安装并保留已有数据，
用户可见名称为“火爆狂飙复仇”。
优化前 APK 保存在 work/火爆狂飙复仇-优化前.apk。
不要用卸载重装进行对比，以免清除游戏数据。

第四轮已覆盖安装并启动，SHA256：C23057E80217D032CA62A3B109FBFB1B232B874C8CA7D0EFDB0BC4FC79247645。
符号保存在 work/opt4-symbols，输出包 output/火爆狂飙复仇.apk 与已安装版本一致。
启动画面正常；追加 30 秒采样 br-opt4-racing 共 22494 样本，无丢样。
结束截图为选车/系统性能设置叠层，56.9 FPS、游戏 9.10 ms、渲染 8.33 ms、GPU 4.29 ms。
采样混入菜单及用户系统设置操作，不能作为固定行驶场景或优化收益证据。
日志 22:52:49 窗口为 93 帧/约 2 秒，record 10.888 ms、fence 9.292 ms，
之后约 107–109 帧/2 秒；仍未证明稳定 60。没有修改用户的系统性能配置。
