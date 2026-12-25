<#
.SYNOPSIS
    生成 DuiLib 内置图标库的「图标名清单」文档（docs/icons/*.md）。

.DESCRIPTION
    【为什么需要】
    DuiLib 内置 6 套图标库共 15,880 个图标。图标名为方便查找而保留明文，
    但分散在 src/DuiLib/Icons 下的 6 个 *IconsData.cpp 里，且单个文件最多
    5000 多行。人与智能体都缺一个「有哪些图标」的清单入口。

    本脚本从各 *IconsData.cpp 的名称数组（`const wchar_t* const g_xxxNames[]`）
    提取全部图标名，按首字符分组生成 Markdown 清单，供检索与浏览。

    【为什么不用解压】
    gen_icon_data.ps1 生成的数据文件里，SVG 被 deflate 压缩，但**图标名是明文**：

        const wchar_t* const g_bootstrapIconsNames[2079] = {
            L"0-circle-fill",
            L"0-circle",
            ...

    因此本脚本只需正则匹配名称行，无需解压 SVG，速度快且不依赖 zlib。

    【依赖关系】
    * 输入：src/DuiLib/Icons/*IconsData.cpp（压缩格式数据文件，名字明文）
    * 输出：docs/icons/<库名>.md
    * 配套：tools/gen_icon_data.ps1（生成压缩数据）；图标库更新后应重跑本脚本

.PARAMETER OutDir
    输出目录，默认 <仓库根>\docs\icons。

.PARAMETER Check
    只校验条数与源码声明是否一致，不写文件。
    用于 CI 或改动后确认文档未过期。

.EXAMPLE
    # 生成/更新全部清单文档
    .\gen_icon_docs.ps1

    # 只校验（不写文件）
    .\gen_icon_docs.ps1 -Check

.NOTES
    【输出格式约定】
    - 全部写 CRLF、无 BOM，与仓库 .editorconfig / .gitattributes 一致。
    - 名称按 OrdinalIgnoreCase 升序排列；按首字符分为 0-9 / a-z / 其他。
    - 每组一个代码块，每行一个名字 —— 便于 grep（命中行即图标名，无噪音）。

    【智能体查找用法】
      grep "settings" docs/icons/          # 跨库查含 settings 的图标名
      read docs/icons/lucide.md            # 列出某库全部图标
      read docs/icons/README.md            # 了解各库风格差异后再选库
#>

param(
    [string]$OutDir,
    [switch]$Check
)

$ErrorActionPreference = 'Stop'

# ---- 路径全部相对本脚本推导，不写死机器相关绝对路径 ----
$repoRoot = Split-Path -Parent $PSScriptRoot                  # tools 的上一级 = 仓库根
$iconsDir = Join-Path $repoRoot 'src\DuiLib\Icons'
if (-not $OutDir) { $OutDir = Join-Path $repoRoot 'docs\icons' }
$OutDir = [System.IO.Path]::GetFullPath($OutDir)

# ---- 库元信息：与 gen_icon_data.ps1 中的 Sym/Count 命名保持一致 ----
# Style 为实测结果（采样各库 60 条 SVG 得出），供使用者选库参考。
$libs = @(
    @{
        Lib = 'bsicon'; Data = 'BootstrapIconsData'; Sym = 'g_bootstrapIcons'; Count = 'g_bootstrapIconCount'
        Cls = 'BootstrapIcons'; Canvas = '16×16'
        Style = '实心填充（`fill="currentColor"`）'
        Note = '线性与实心混合命名；`-fill` 后缀多为实心变体'
    },
    @{
        Lib = 'iconpark'; Data = 'IconParkIconsData'; Sym = 'g_iconParkIcons'; Count = 'g_iconParkIconCount'
        Cls = 'IconParkIcons'; Canvas = '48×48'
        Style = '以 `fill="none"` + 描边为主，部分为多色'
        Note = '画布最大、细节最多；同图标常有 `-one`/`-two` 等变体'
    },
    @{
        Lib = 'lucide'; Data = 'LucideIconsIconsData'; Sym = 'g_lucideIconsIcons'; Count = 'g_lucideIconsIconCount'
        Cls = 'LucideIcons'; Canvas = '24×24'
        Style = '线性描边（`stroke="currentColor"` + `fill="none"`）'
        Note = '线条统一、现代感强；适合工具栏与按钮'
    },
    @{
        Lib = 'remixicon'; Data = 'RemixIconIconsData'; Sym = 'g_remixIconIcons'; Count = 'g_remixIconIconCount'
        Cls = 'RemixIconIcons'; Canvas = '24×24'
        Style = '实心填充（`fill="currentColor"`）'
        Note = '常见 `-line` / `-fill` 成对命名，可按需选线性或实心'
    },
    @{
        Lib = 'tabler-filled'; Data = 'TablerFilledIconsData'; Sym = 'g_tablerFilledIcons'; Count = 'g_tablerFilledIconCount'
        Cls = 'TablerFilledIcons'; Canvas = '24×24'
        Style = '实心填充（`fill="currentColor"`）'
        Note = 'Tabler 的实心版；图标数较少但风格统一'
    },
    @{
        Lib = 'tabler-outline'; Data = 'TablerOutlineIconsData'; Sym = 'g_tablerOutlineIcons'; Count = 'g_tablerOutlineIconCount'
        Cls = 'TablerOutlineIcons'; Canvas = '24×24'
        Style = '线性描边（`stroke="currentColor"` + `fill="none"`）'
        Note = '条目最多（5000+），覆盖面最广；与 tabler-filled 同名互补'
    }
)

# ---- 按 CRLF、无 BOM 写文本（仓库硬约束） ----
function Write-TextCrlf([string]$path, [string]$content) {
    $normalized = ($content -replace "`r`n", "`n") -replace "`n", "`r`n"
    [System.IO.File]::WriteAllText($path, $normalized, (New-Object System.Text.UTF8Encoding($false)))
}

# ---- 从数据文件提取图标名 + 声明的总数 ----
function Read-IconNames([string]$path, [string]$countSym) {
    $text = [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)

    # 声明的总数：const int g_xxxIconCount = N;
    $declared = -1
    $mCount = [regex]::Match($text, [regex]::Escape($countSym) + '\s*=\s*(\d+)')
    if ($mCount.Success) { $declared = [int]$mCount.Groups[1].Value }

    # 名称数组行：`    L"name",` —— 只匹配独占一行的名称，避开 SVG 内容
    $names = New-Object System.Collections.Generic.List[string]
    foreach ($line in ($text -split "`r?`n")) {
        $m = [regex]::Match($line, '^\s+L"((?:[^"\\]|\\.)*)",\s*$')
        if ($m.Success) { $names.Add($m.Groups[1].Value) }
    }
    return @{ Names = $names; Declared = $declared }
}

# ---- 分组键：数字归 "0-9"，字母按小写，其余归 "符号" ----
function Get-GroupKey([string]$name) {
    if ([string]::IsNullOrEmpty($name)) { return '符号' }
    $c = $name[0]
    if ($c -ge '0' -and $c -le '9') { return '0-9' }
    if (($c -ge 'a' -and $c -le 'z') -or ($c -ge 'A' -and $c -le 'Z')) { return ([string]$c).ToLowerInvariant() }
    return '符号'
}

if (-not (Test-Path $iconsDir)) { Write-Error "图标数据目录不存在: $iconsDir"; exit 1 }
if (-not $Check -and -not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

Write-Host "数据目录: $iconsDir"
Write-Host "输出目录: $OutDir"
Write-Host "模式: $(if($Check){'仅校验'}else{'生成文档'})"
Write-Host ""

$summary = @()
$mismatch = @()

foreach ($lib in $libs) {
    $src = Join-Path $iconsDir ($lib.Data + '.cpp')
    if (-not (Test-Path $src)) {
        Write-Warning "跳过（文件不存在）: $src"
        continue
    }

    $info = Read-IconNames $src $lib.Count
    $names = $info.Names
    $declared = $info.Declared
    $ok = ($declared -lt 0) -or ($names.Count -eq $declared)
    if (-not $ok) { $mismatch += ("{0}: 解析 {1} != 声明 {2}" -f $lib.Lib, $names.Count, $declared) }

    $summary += [PSCustomObject]@{
        Lib = $lib.Lib; Count = $names.Count; Declared = $declared; Ok = $ok
    }

    if ($Check) { continue }

    # 按 OrdinalIgnoreCase 升序，再按首字符分组
    $sorted = $names | Sort-Object -Property @{ Expression = { $_ } } -CaseSensitive:$false
    $groups = [ordered]@{}
    foreach ($n in $sorted) {
        $k = Get-GroupKey $n
        if (-not $groups.Contains($k)) { $groups[$k] = New-Object System.Collections.Generic.List[string] }
        $groups[$k].Add($n)
    }
    # 组顺序：0-9 最前，其余按字母，符号最后
    $orderKeys = @()
    if ($groups.Contains('0-9')) { $orderKeys += '0-9' }
    $orderKeys += ($groups.Keys | Where-Object { $_ -match '^[a-z]$' } | Sort-Object)
    if ($groups.Contains('符号')) { $orderKeys += '符号' }

    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine("# $($lib.Lib)")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine('> 本文件由 `tools/gen_icon_docs.ps1` 从 `src/DuiLib/Icons/' + $lib.Data + '.cpp` 自动生成，勿手改。')
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("| | |")
    [void]$sb.AppendLine("|--|--|")
    [void]$sb.AppendLine("| XML 属性 | ``$($lib.Lib)`` |")
    [void]$sb.AppendLine("| C++ 类 | ``DuiLib::$($lib.Cls)`` |")
    [void]$sb.AppendLine("| 条目数 | $($names.Count) |")
    [void]$sb.AppendLine("| 画布尺寸 | $($lib.Canvas) |")
    [void]$sb.AppendLine("| 视觉风格 | $($lib.Style) |")
    [void]$sb.AppendLine("| 特点 | $($lib.Note) |")
    [void]$sb.AppendLine("| 数据源 | ``src/DuiLib/Icons/$($lib.Data).cpp`` |")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("### 用法")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine('```xml')
    [void]$sb.AppendLine("<SvgBox $($lib.Lib)=`"图标名`" width=`"24`" height=`"24`" />")
    [void]$sb.AppendLine("<Button $($lib.Lib)=`"图标名`" text=`"按钮`" />")
    [void]$sb.AppendLine('```')
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine('```cpp')
    [void]$sb.AppendLine("// 按名取 SVG（UTF-8，返回库内静态数据，勿 free）")
    [void]$sb.AppendLine("const char* svg = DuiLib::$($lib.Cls)::GetIcon(_T(`"图标名`"));")
    [void]$sb.AppendLine('```')
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("### 图标清单")
    [void]$sb.AppendLine("")

    foreach ($k in $orderKeys) {
        [void]$sb.AppendLine("#### $k")
        [void]$sb.AppendLine("")
        [void]$sb.AppendLine('```')
        foreach ($n in $groups[$k]) { [void]$sb.AppendLine($n) }
        [void]$sb.AppendLine('```')
        [void]$sb.AppendLine("")
    }

    $outFile = Join-Path $OutDir ($lib.Lib + '.md')
    Write-TextCrlf $outFile $sb.ToString()

    "  {0,-16} {1,5} 个  分组 {2,2}  -> {3}.md" -f $lib.Lib, $names.Count, $orderKeys.Count, $lib.Lib
}

# ---- 校验汇总 ----
Write-Output ""
Write-Output "=== 条数校验（解析 vs 源码声明） ==="
foreach ($s in $summary) {
    "  {0,-16} 解析 {1,5}  声明 {2,5}  {3}" -f $s.Lib, $s.Count, $s.Declared, $(if ($s.Ok) { 'OK' } else { '!! 不匹配' })
}
$total = ($summary | Measure-Object -Property Count -Sum).Sum
"  合计 {0:N0} 个图标" -f $total

if ($mismatch.Count -gt 0) {
    Write-Output ""
    Write-Error ("以下库条数不一致：" + ($mismatch -join '; '))
    exit 1
}
if ($Check) {
    Write-Output ""
    Write-Output "校验通过（未写文件）。"
}
else {
    Write-Output ""
    Write-Output "文档已生成到: $OutDir"
}
