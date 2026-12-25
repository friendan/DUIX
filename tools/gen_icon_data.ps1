<#
.SYNOPSIS
    重新生成 DuiLib 内置图标库的压缩数据文件（*IconsData.cpp / *IconsData.h）。

.DESCRIPTION
    【背景】
    DuiLib 内置 6 套开源 SVG 图标库（Bootstrap / IconPark / Lucide / RemixIcon /
    Tabler-Filled / Tabler-Outline），明文合计约 10.2 MB。这些数据在源码中是
    「整条数组」形状：

        const IconEntry g_bootstrapIcons[2079] = {
            {L"0-circle-fill", "<svg ...>"},
            ...
        };

    因为 CSvgBoxUI::SetAttribute 硬引用了每个库的 GetIcon()，窗口被链接时
    整张表都会被拉进 .rdata，链接器无法按条目裁剪（裁剪粒度是符号，不是数组元素）。
    结果：即使用户一个图标都没用，exe 也会背上全部 SVG 明文。

    【做法】
    把每条 SVG 以 '\0' 结尾拼成一个大缓冲，整体 raw-deflate 压缩，另存
    「名称表 + 偏移表 + 压缩体」。SVG 是纯文本且重复度极高（每条都带
    `<svg xmlns=... viewBox=...>` 前缀），实测可压到约 17%，exe 里的
    .rdata 体积下降约 8.4 MB。运行时由 DuiLib 的 CIconBlobStore
    （src/DuiLib/Icons/UIIconBlob.h）在首次访问某库时一次性解压到常驻缓冲，
    之后按偏移切片，零拷贝返回 const char*。图标内容与数量完全保留，
    只是存储形态从明文变成压缩体。

    【生成物格式】
    每个库生成一对文件：
      *IconsData.h  声明 6 个符号：Count / Names[] / Offsets[] /
                    Blob[] / BlobSize / UnpackedSize
      *IconsData.cpp 定义上述符号

    压缩使用的是「raw deflate」（无 zlib 头尾），对应 zlib 侧的
    inflateInit2(&strm, -15)。这与 .NET DeflateStream 的默认输出一致，
    也是 CIconBlobStore::Load 里 windowBits 取负数的原因。

.PARAMETER Verify
    只做解析与条目数交叉校验，不生成任何文件。
    用于确认输入源没被改坏。

.PARAMETER InDir
    明文数据源目录，需包含 6 个 {库名}IconsData.cpp。
    默认 <仓库根>\src\DuiLib\Icons。

.PARAMETER OutDir
    生成产物输出目录。默认 <本脚本目录>\out。
    生成后建议先比对内容，确认无误再覆盖到 InDir。

.PARAMETER Apply
    生成后直接把 *IconsData.cpp / .h 覆盖到 InDir，
    并把被覆盖的原文件备份为 <文件名>.bak。
    不加此开关时只写 OutDir，不动源码树。

.EXAMPLE
    # 1) 先验证输入源可解析、条目数与声明一致
    .\gen_icon_data.ps1 -Verify

    # 2) 生成到 tools\out，人工确认后再手动拷贝
    .\gen_icon_data.ps1

    # 3) 一步到位覆盖源码（原文件留 .bak）
    .\gen_icon_data.ps1 -Apply

.NOTES
    【重要】输入必须是「明文格式」的 Data.cpp
    本脚本只能解析 `{L"name", "<svg ...>"}` 这种明文形态。仓库里现有的
    *IconsData.cpp 已经是压缩输出格式，不能作为输入再次喂给本脚本
    （脚本会检测并报错退出）。

    因此更新图标库的正确流程是：
      1. 用上游图标库（如 bootstrap-icons / lucide 的 npm 包）
         重新导出成明文 Data.cpp，放回 src\DuiLib\Icons\；
      2. 跑本脚本 -Verify 确认条目数；
      3. 跑本脚本（或 -Apply）生成压缩数据；
      4. 重新编译 DuiLib。

    【转义序列依赖】
    解析器只处理 \" \n \\ 三种转义 —— 这是实测全仓库明文数据实际出现的全部种类。
    若上游导出格式引入了其它转义（\t、\uXXXX 等），脚本会打印警告并把该转义
    原样保留（可能导致该条 SVG 内容不符），此时需要扩展 Unescape-CppString。

    【换行符】
    生成的 .cpp/.h 一律写 CRLF、无 BOM，与仓库 .editorconfig / .gitattributes
    的约定一致。禁止改成 LF。

    【依赖】
    Windows PowerShell 5.1 或 PowerShell 7+，仅用 .NET 内置类型
    （System.IO.Compression.DeflateStream），无需 zlib/7z 等外部工具。
#>

param(
    [switch]$Verify,
    [string]$InDir,
    [string]$OutDir,
    [switch]$Apply
)

$ErrorActionPreference = 'Stop'

# ---- 路径解析：全部相对本脚本位置推导，不写死任何机器上的绝对路径 ----
$duixRoot = Split-Path -Parent $PSScriptRoot                  # <仓库根>
if (-not $InDir)  { $InDir  = Join-Path $duixRoot 'src\DuiLib\Icons' }
if (-not $OutDir) { $OutDir = Join-Path $PSScriptRoot 'out' }
$InDir  = [System.IO.Path]::GetFullPath($InDir)
$OutDir = [System.IO.Path]::GetFullPath($OutDir)

# ---- 库清单：Data 文件名 / 符号前缀 / 计数符号名 / 类名 / XML 属性名 ----
# Sym 是生成符号（Names/Offsets/Blob/BlobSize/UnpackedSize）的公共前缀；
# Count 沿用原有命名，便于与既有代码和文档对齐。
$libs = @(
    @{ Data = 'BootstrapIconsData';     Sym = 'g_bootstrapIcons';     Count = 'g_bootstrapIconCount';     Cls = 'BootstrapIcons';     Prefix = 'bsicon' },
    @{ Data = 'IconParkIconsData';      Sym = 'g_iconParkIcons';      Count = 'g_iconParkIconCount';      Cls = 'IconParkIcons';      Prefix = 'iconpark' },
    @{ Data = 'LucideIconsIconsData';   Sym = 'g_lucideIconsIcons';   Count = 'g_lucideIconsIconCount';   Cls = 'LucideIcons';        Prefix = 'lucide' },
    @{ Data = 'RemixIconIconsData';     Sym = 'g_remixIconIcons';     Count = 'g_remixIconIconCount';     Cls = 'RemixIconIcons';     Prefix = 'remixicon' },
    @{ Data = 'TablerFilledIconsData';  Sym = 'g_tablerFilledIcons';  Count = 'g_tablerFilledIconCount';  Cls = 'TablerFilledIcons';  Prefix = 'tabler-filled' },
    @{ Data = 'TablerOutlineIconsData'; Sym = 'g_tablerOutlineIcons'; Count = 'g_tablerOutlineIconCount'; Cls = 'TablerOutlineIcons'; Prefix = 'tabler-outline' }
)

# ---------------------------------------------------------------------------
# C++ 字符串字面量转义还原：仅处理 \" \n \\（见 .NOTES 的依赖说明）
# ---------------------------------------------------------------------------
function Unescape-CppString([string]$s) {
    $sb = New-Object System.Text.StringBuilder ($s.Length)
    $i = 0
    while ($i -lt $s.Length) {
        $c = $s[$i]
        if ($c -eq '\' -and ($i + 1) -lt $s.Length) {
            $n = $s[$i + 1]
            if ($n -eq '"')  { [void]$sb.Append('"');  $i += 2; continue }
            if ($n -eq 'n')  { [void]$sb.Append("`n"); $i += 2; continue }
            if ($n -eq '\')  { [void]$sb.Append('\');  $i += 2; continue }
            Write-Warning "遇到未知转义序列 \'$n'，已原样保留；如内容不符请扩展 Unescape-CppString"
            [void]$sb.Append($c); $i++; continue
        }
        [void]$sb.Append($c); $i++
    }
    return $sb.ToString()
}

# ---------------------------------------------------------------------------
# 生成 C++ 字符串字面量：转义 " \ 与换行；CR 丢弃（统一成 \n，与原文一致）
# ---------------------------------------------------------------------------
function Escape-CppLiteral([string]$s) {
    $sb = New-Object System.Text.StringBuilder ($s.Length + 16)
    foreach ($ch in $s.ToCharArray()) {
        switch ($ch) {
            '"'  { [void]$sb.Append('\"'); continue }
            "`n" { [void]$sb.Append('\n'); continue }
            "`r" { continue }
            '\'  { [void]$sb.Append('\\'); continue }
            default { [void]$sb.Append($ch) }
        }
    }
    return $sb.ToString()
}

# ---------------------------------------------------------------------------
# 解析明文 Data.cpp → 返回 @{Name; Svg} 列表
# ---------------------------------------------------------------------------
function Parse-DataCpp([string]$path) {
    $text = [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)
    $rx = [regex]'\{\s*L"((?:[^"\\]|\\.)*)"\s*,\s*"((?:[^"\\]|\\.)*)"\s*\}'
    $list = New-Object System.Collections.Generic.List[object]
    foreach ($m in $rx.Matches($text)) {
        $list.Add([PSCustomObject]@{
            Name = (Unescape-CppString $m.Groups[1].Value)
            Svg  = (Unescape-CppString $m.Groups[2].Value)
        })
    }
    return ,$list
}

# ---------------------------------------------------------------------------
# 判断输入是否已是本脚本的压缩输出（避免把压缩体当明文再压一遍）
# ---------------------------------------------------------------------------
function Test-AlreadyCompressed([string]$path) {
    $text = [System.IO.File]::ReadAllText($path, [System.Text.Encoding]::UTF8)
    return ($text -match 'Blob\[\d*\]\s*=' -or $text -match 'UnpackedSize\s*=')
}

# ---------------------------------------------------------------------------
# 按 CRLF、无 BOM 写文本（仓库硬约束）
# ---------------------------------------------------------------------------
function Write-TextCrlf([string]$path, [string]$content) {
    $normalized = ($content -replace "`r`n", "`n") -replace "`n", "`r`n"
    [System.IO.File]::WriteAllText($path, $normalized, (New-Object System.Text.UTF8Encoding($false)))
}

Write-Host "输入目录: $InDir"
Write-Host "输出目录: $OutDir"
if ($Verify) { Write-Host "模式: 仅校验（-Verify）" }
elseif ($Apply) { Write-Host "模式: 生成并覆盖源码（-Apply）" }
else { Write-Host "模式: 仅生成到输出目录" }
Write-Host ""

if (-not (Test-Path $InDir)) { Write-Error "输入目录不存在: $InDir"; exit 1 }
if (-not $Verify) {
    if (-not (Test-Path $OutDir)) { New-Item -ItemType Directory -Path $OutDir -Force | Out-Null }
}

$summary = @()
$generated = @()

foreach ($lib in $libs) {
    $src = Join-Path $InDir ($lib.Data + '.cpp')
    if (-not (Test-Path $src)) { Write-Warning "跳过（文件不存在）: $src"; continue }

    if (Test-AlreadyCompressed $src) {
        $msg = ("输入已是压缩格式，无法作为明文源解析:{0}" +
            "  {1}{0}" +
            "仓库里现有的 *IconsData.cpp 是本脚本的输出，不能再次作为输入。{0}" +
            "要重新生成，请先用上游图标库导出明文 Data.cpp 放回:{0}" +
            "  {2}{0}" +
            "（详见本脚本头部 .NOTES）") -f "`n", $src, $InDir
        Write-Host $msg -ForegroundColor Red
        exit 1
    }

    $entries = Parse-DataCpp $src

    # 交叉校验：源文件里声明的条目数应等于实际解析到的条数
    $text = [System.IO.File]::ReadAllText($src, [System.Text.Encoding]::UTF8)
    $declCount = -1
    $mCount = [regex]::Match($text, [regex]::Escape($lib.Count) + '\s*=\s*(\d+)')
    if ($mCount.Success) { $declCount = [int]$mCount.Groups[1].Value }

    $summary += [PSCustomObject]@{
        Lib    = $lib.Data
        Parsed = $entries.Count
        Declared = $declCount
        Match  = ($entries.Count -eq $declCount)
    }

    if ($Verify) { continue }

    $n = $entries.Count
    if ($n -le 0) { Write-Warning "解析到 0 条，跳过: $($lib.Data)"; continue }

    # 1) 拼接 SVG（每条以 '\0' 结尾），同时记录偏移
    $ms = New-Object System.IO.MemoryStream
    $offsets = New-Object 'System.UInt32[]' $n
    for ($i = 0; $i -lt $n; $i++) {
        $offsets[$i] = [uint32]$ms.Length
        $bytes = [System.Text.Encoding]::UTF8.GetBytes($entries[$i].Svg)
        $ms.Write($bytes, 0, $bytes.Length)
        $ms.WriteByte(0)
    }
    $raw = $ms.ToArray()
    $ms.Dispose()

    # 2) raw deflate 压缩（对应 zlib inflateInit2(-15)）
    $outStream = New-Object System.IO.MemoryStream
    $ds = New-Object System.IO.Compression.DeflateStream(
        $outStream, [System.IO.Compression.CompressionLevel]::Optimal, $true)
    $ds.Write($raw, 0, $raw.Length)
    $ds.Flush(); $ds.Dispose()
    $comp = $outStream.ToArray()
    $outStream.Dispose()

    # 3) 生成 .cpp
    $sb = New-Object System.Text.StringBuilder
    [void]$sb.AppendLine("// 自动生成：$($lib.Cls) 图标数据（SVG 整体 deflate 压缩，运行时惰性解压）")
    [void]$sb.AppendLine("// 由 tools/gen_icon_data.ps1 生成，勿手改。")
    [void]$sb.AppendLine("// 原始 $($raw.Length) 字节 → 压缩后 $($comp.Length) 字节" +
        "（$([Math]::Round($comp.Length / $raw.Length * 100, 1))%）。")
    [void]$sb.AppendLine("// 解压与切片见 src/DuiLib/Icons/UIIconBlob.cpp 的 CIconBlobStore。")
    [void]$sb.AppendLine("#include `"$($lib.Data).h`"")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("namespace DuiLib {")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("const int $($lib.Count) = $n;")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("// 图标名（不压缩；UTF-16 字面量，总量远小于 SVG）")
    [void]$sb.AppendLine("const wchar_t* const $($lib.Sym)Names[$n] = {")
    for ($i = 0; $i -lt $n; $i++) {
        [void]$sb.AppendLine("    L`"$(Escape-CppLiteral $entries[$i].Name)`",")
    }
    [void]$sb.AppendLine("};")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("// 每条 SVG 在解压缓冲中的起始偏移（UTF-8，'\0' 结尾）")
    [void]$sb.AppendLine("const unsigned int $($lib.Sym)Offsets[$n] = {")
    for ($i = 0; $i -lt $n; $i += 16) {
        $end = [Math]::Min($i + 15, $n - 1)
        $chunk = ($offsets[$i..$end] | ForEach-Object { $_.ToString() }) -join ', '
        [void]$sb.AppendLine("    $chunk,")
    }
    [void]$sb.AppendLine("};")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("// raw deflate 压缩的 SVG 拼接体")
    [void]$sb.AppendLine("const unsigned char $($lib.Sym)Blob[$($comp.Length)] = {")
    for ($i = 0; $i -lt $comp.Length; $i += 24) {
        $end = [Math]::Min($i + 23, $comp.Length - 1)
        $chunk = ($comp[$i..$end] | ForEach-Object { $_.ToString() }) -join ','
        [void]$sb.AppendLine("    $chunk,")
    }
    [void]$sb.AppendLine("};")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("const unsigned int $($lib.Sym)BlobSize = $($comp.Length);")
    [void]$sb.AppendLine("const unsigned int $($lib.Sym)UnpackedSize = $($raw.Length);")
    [void]$sb.AppendLine("")
    [void]$sb.AppendLine("} // namespace DuiLib")

    $outCpp = Join-Path $OutDir ($lib.Data + '.cpp')
    Write-TextCrlf $outCpp $sb.ToString()

    # 4) 生成 .h
    $sh = New-Object System.Text.StringBuilder
    [void]$sh.AppendLine("// 自动生成：$($lib.Cls) 压缩图标数据声明，勿手改。")
    [void]$sh.AppendLine("// 由 tools/gen_icon_data.ps1 生成。")
    [void]$sh.AppendLine("#pragma once")
    [void]$sh.AppendLine("")
    [void]$sh.AppendLine("namespace DuiLib")
    [void]$sh.AppendLine("{")
    [void]$sh.AppendLine("`textern const int $($lib.Count);")
    [void]$sh.AppendLine("`textern const wchar_t* const $($lib.Sym)Names[];")
    [void]$sh.AppendLine("`textern const unsigned int $($lib.Sym)Offsets[];")
    [void]$sh.AppendLine("`textern const unsigned char $($lib.Sym)Blob[];")
    [void]$sh.AppendLine("`textern const unsigned int $($lib.Sym)BlobSize;")
    [void]$sh.AppendLine("`textern const unsigned int $($lib.Sym)UnpackedSize;")
    [void]$sh.AppendLine("}")

    $outH = Join-Path $OutDir ($lib.Data + '.h')
    Write-TextCrlf $outH $sh.ToString()

    $generated += $outCpp
    $generated += $outH

    Write-Output ('  {0,-24} {1,5} 条  原始 {2,10:N0} → 压缩 {3,9:N0} 字节 ({4,5:N1}%)' -f `
        $lib.Data, $n, $raw.Length, $comp.Length, ($comp.Length / $raw.Length * 100))
}

# ---- 条目数校验汇总 ----
Write-Output ''
Write-Output '=== 解析校验（条目数 vs 源文件声明数） ==='
if ($summary.Count -eq 0) {
    Write-Error "没有解析到任何库，请检查 -InDir 是否指向明文数据目录: $InDir"
    exit 1
}
foreach ($s in $summary) {
    '  {0,-24} 解析 {1,5}  声明 {2,5}  {3}' -f `
        $s.Lib, $s.Parsed, $s.Declared, $(if ($s.Match) { 'OK' } else { '!! 不匹配' })
}
$mismatch = @($summary | Where-Object { -not $_.Match })
if ($mismatch.Count -gt 0) {
    Write-Error '存在条目数不匹配的库，已中止（未覆盖源码）'
    exit 1
}
Write-Output '  全部通过。'

# ---- 可选：直接覆盖源码树 ----
if (-not $Verify -and $Apply -and $generated.Count -gt 0) {
    Write-Output ''
    Write-Output "=== 覆盖源码（原文件备份为 *.bak） ==="
    foreach ($g in $generated) {
        $name = Split-Path $g -Leaf
        $dst  = Join-Path $InDir $name
        if (Test-Path $dst) {
            Copy-Item $dst ($dst + '.bak') -Force
        }
        Copy-Item $g $dst -Force
        Write-Output "  $name"
    }
    Write-Output '  完成。请重新编译 DuiLib 使新数据生效。'
}
elseif (-not $Verify) {
    Write-Output ''
    Write-Output "生成完毕，产物在: $OutDir"
    Write-Output "确认无误后可加 -Apply 一步覆盖，或手动拷贝到: $InDir"
}
