# 双板型固件基准与回退

2026-12-15 在独立目录对 `c888efcbf6f57974e59d33323a7b99e57f8b80ae` 完成两次 ESP32-P4 全量构建。使用 ESP-IDF v5.5.5、GCC 14.2.0，反向检查确认已应用项目的 PPA 旋转和 MPLL 校准补丁。未连接、刷写或验收设备。

| 检查项 | Tab5 | Tab5X |
| --- | --- | --- |
| P4 修订分支 | 小于 3.0，最低 v1.0 | 3.0 及以上分支，当前默认最低 v3.1 |
| `ESP32P4_SELECTS_REV_LESS_V3` | y | n |
| CPU / PSRAM 时钟 | 360 / 200 MHz | 400 / 250 MHz |
| L2 缓存行与绘制缓冲对齐 | 64 B | 128 B |
| ESP-Hosted 传输缓冲 | PSRAM | 内部 RAM |
| 应用镜像字节数 | 5,654,976 | 5,681,792 |

两版均选中深色主题、Montserrat 22 和 C 库内存分配器。应用分区位于 `0x10000`，大小 10 MiB。配置来源为该提交的 `platforms/tab5/sdkconfig.defaults`、`main/Kconfig.projbuild`、`main/idf_component.yml` 以及 IDF 自身默认值。Tab5 只追加一项修订选择。

## 独立重建

从仓库根目录导出基准。按照该提交 README 准备并激活带补丁的 ESP-IDF v5.5.5。下面的命令只构建文件，不覆盖当前分支或本地 sdkconfig。

```sh
set -eu
base=$(mktemp -d)
git archive c888efcbf6f57974e59d33323a7b99e57f8b80ae | tar -x -C "$base"
cd "$base"
git -C "$IDF_PATH" apply --reverse --check --include='components/esp_driver_ppa/src/ppa_srm.c' "$base/patches/esp-idf-e106b16-ppa-rotation.patch"
git -C "$IDF_PATH" apply --reverse --check "$base/patches/esp-idf-f957936-mpll-calibration.patch"
python3 fetch_repos.py
cd platforms/tab5
printf '%s\n' CONFIG_ESP32P4_SELECTS_REV_LESS_V3=y > "$base/tab5.defaults"
idf.py -B "$base/build_tab5" -D SDKCONFIG="$base/tab5.sdkconfig" -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;$base/tab5.defaults" build
idf.py -B "$base/build_tab5x" -D SDKCONFIG="$base/tab5x.sdkconfig" -D SDKCONFIG_DEFAULTS=sdkconfig.defaults build
```

原版依赖使用当时的 `repos.json`，四个版本依次为 Mooncake v2.1.0、Mooncake Log v1.0.0、LVGL v9.5.0、Smooth UI Toolkit v2.14.0。此次构建复用了与版本匹配的本地源码和 IDF 组件缓存。复现时核对生成的两份 sdkconfig、分区表和各自构建目录的 `m5stack_tab5.bin`。两版文件同名，保存时连同各自的构建目录和烧录参数区分板型。

## 需要回退时

停止交付出现阻断问题的版本。先确认目标芯片修订和对应板型，再从此提交独立重建，按原 README 选用对应构建目录的烧录参数。不要把应用镜像当成整片镜像，也不要跨板型混刷。回退后按[主页和窗口基准](README.md)复核显示、触摸、背光及 AP 启动。应用运行时不提供旧引擎切换。
