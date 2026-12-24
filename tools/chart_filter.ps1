#Requires -Version 5.1
<#
    chart_filter.ps1 —— 谱面事件 / 装饰过滤
    入口是同目录的 chart_filter.bat：把 .adofai 拖到 bat 上即可交互操作。

    流程：先打印事件类型统计 → 输入要移除的事件编号 → 打印装饰统计 →
          输入要移除的装饰编号 → 生成 <原名>_filtered.adofai（源文件不动）。

    参数（可跳过交互，脚本化调用时用）：
        -Path             谱面路径，拖拽时由 bat 传入
        -DropEvents       直接指定要移除的事件类型，如 -DropEvents MoveCamera,Flash
        -DropDecorations  直接指定要移除的装饰图片名，如 -DropDecorations bg.jpg
        -Output           指定输出路径；默认 <原名>_filtered.adofai，重名自动加序号

    实现说明：动作/装饰在这类谱面里是「一行一个 JSON 对象」，因此按整行做文本删除，
    未被删除的行逐字节保留（BOM、换行、小数写法都不动）；删完会重新解析校验，
    一旦行数与预期不符就退回「对象级过滤 + 重新序列化」的兜底路径。
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)][string]$Path,
    [string[]]$DropEvents,
    [string[]]$DropDecorations,
    [string]$Output
)

$ErrorActionPreference = 'Stop'

function Write-Rule {
    Write-Host ('-' * 62) -ForegroundColor DarkGray
}

function Show-Stats {
    param([object[]]$Stats, [string]$Unit)
    $i = 0
    foreach ($g in $Stats) {
        $i++
        $name = if ($g.Name) { [string]$g.Name } else { '(空)' }
        Write-Host ('  {0,2}. {1,-22} {2,5} {3}' -f $i, $name, $g.Count, $Unit)
    }
}

# 解析 "1,2,5" / "3-6" / "1 2 5" 这类输入，返回去重后的序号数组
function ConvertTo-Selection {
    param([string]$InputText, [int]$Max)
    $picked = New-Object System.Collections.Generic.List[int]
    if (-not $InputText) { return $picked.ToArray() }
    foreach ($tok in ($InputText -split '[,，、;；\s]+')) {
        if (-not $tok) { continue }
        if ($tok -match '^(\d+)\s*[-~]\s*(\d+)$') {
            $a = [int]$Matches[1]; $b = [int]$Matches[2]
            if ($a -gt $b) { $t = $a; $a = $b; $b = $t }
            for ($i = $a; $i -le $b; $i++) {
                if ($i -ge 1 -and $i -le $Max -and -not $picked.Contains($i)) { [void]$picked.Add($i) }
            }
        }
        elseif ($tok -match '^\d+$') {
            $i = [int]$tok
            if ($i -ge 1 -and $i -le $Max) {
                if (-not $picked.Contains($i)) { [void]$picked.Add($i) }
            }
            else {
                Write-Host ("  忽略超范围编号 {0}（有效范围 1-{1}）" -f $i, $Max) -ForegroundColor Yellow
            }
        }
        else {
            Write-Host ("  忽略无法识别的输入 {0}" -f $tok) -ForegroundColor Yellow
        }
    }
    return $picked.ToArray()
}

# 装饰的标识：优先图片文件名，其次是文字内容，最后退回 tag
function Get-DecorationName {
    param($Item)
    foreach ($n in @('decorationImage', 'decoration', 'decText', 'text', 'tag')) {
        $p = $Item.PSObject.Properties[$n]
        if ($p -and ($p.Value -is [string]) -and $p.Value) { return $p.Value }
    }
    return '(未命名)'
}

# ---------------- 读入 ----------------
if (-not $Path) {
    Write-Host '请把 .adofai 谱面文件拖到 chart_filter.bat 上。' -ForegroundColor Yellow
    $Path = Read-Host '或手动输入谱面路径'
}
$Path = $Path.Trim().Trim('"')
if (-not (Test-Path -LiteralPath $Path)) {
    Write-Host "找不到文件：$Path" -ForegroundColor Red
    exit 1
}
$src = (Resolve-Path -LiteralPath $Path).Path
if ([System.IO.Path]::GetExtension($src).ToLower() -ne '.adofai') {
    Write-Host '注意：目标不是 .adofai 文件，仍会按 JSON 尝试解析。' -ForegroundColor Yellow
}

$bytes = [System.IO.File]::ReadAllBytes($src)
$hasBom = $bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF
$text = [System.Text.Encoding]::UTF8.GetString($bytes)
if ($hasBom) { $text = $text.Substring(1) }
$nl = if ($text.Contains("`r`n")) { "`r`n" } else { "`n" }

# 谱面里常见「对象末尾多一个逗号」的写法（"eventTag": "", }），ADOFAI 与 PowerShell 7 都吃，
# 但 Windows PowerShell 5.1 的 ConvertFrom-Json 会直接报 Invalid JSON primitive。
# 这里只对解析用的文本做一次「字符串感知」的尾随逗号清理，原文本不改，输出也不改。
function Repair-TrailingCommas {
    param([string]$JsonText)
    $chars = $JsonText.ToCharArray()
    $sb = New-Object System.Text.StringBuilder ($chars.Length)
    $count = 0
    $inString = $false
    $escaped = $false
    for ($i = 0; $i -lt $chars.Length; $i++) {
        $c = $chars[$i]
        if ($inString) {
            if ($escaped) { $escaped = $false }
            elseif ($c -eq '\') { $escaped = $true }
            elseif ($c -eq '"') { $inString = $false }
            [void]$sb.Append($c)
            continue
        }
        if ($c -eq '"') { $inString = $true; [void]$sb.Append($c); continue }
        if ($c -eq ',') {
            $j = $i + 1
            while ($j -lt $chars.Length -and [char]::IsWhiteSpace($chars[$j])) { $j++ }
            if ($j -lt $chars.Length -and ($chars[$j] -eq '}' -or $chars[$j] -eq ']')) { $count++; continue }
        }
        [void]$sb.Append($c)
    }
    [pscustomobject]@{ Text = $sb.ToString(); Count = $count }
}

# 宽容解析：先按标准 JSON 解析，失败再修尾随逗号重试
function ConvertFrom-ChartJson {
    param([string]$JsonText)
    try {
        $obj = $JsonText | ConvertFrom-Json
        return [pscustomobject]@{ Json = $obj; Repaired = 0; Ok = $true; Error = '' }
    }
    catch {
        $firstError = $_.Exception.Message
    }
    $fixed = Repair-TrailingCommas -JsonText $JsonText
    if ($fixed.Count -gt 0) {
        try {
            $obj = $fixed.Text | ConvertFrom-Json
            return [pscustomobject]@{ Json = $obj; Repaired = $fixed.Count; Ok = $true; Error = '' }
        }
        catch {
            return [pscustomobject]@{ Json = $null; Repaired = $fixed.Count; Ok = $false; Error = $_.Exception.Message }
        }
    }
    return [pscustomobject]@{ Json = $null; Repaired = 0; Ok = $false; Error = $firstError }
}

$parse = ConvertFrom-ChartJson -JsonText $text
if (-not $parse.Ok) {
    Write-Host "JSON 解析失败：$($parse.Error)" -ForegroundColor Red
    Write-Host "文件：$src"
    Write-Host '（如果这份谱面在 ADOFAI 里能正常打开，多半是尾随逗号之外的写法问题，把文件发我看看。）' -ForegroundColor DarkGray
    exit 1
}
$json = $parse.Json
if ($parse.Repaired -gt 0) {
    Write-Host ("提示：谱面里有 {0} 处对象末尾多余逗号，已按宽容模式解析（输出保持原样）。" -f $parse.Repaired) -ForegroundColor DarkYellow
}

$events = @()
if ($json.PSObject.Properties['actions']) { $events = @($json.actions) }
$decos = @()
if ($json.PSObject.Properties['decorations']) { $decos = @($json.decorations) }

$evStats = @($events | Group-Object -Property eventType | Sort-Object -Property Count -Descending)
$decoStats = @()
if ($decos.Count -gt 0) {
    $decoStats = @($decos | Group-Object -Property { Get-DecorationName $_ } | Sort-Object -Property Count -Descending)
}

Write-Host ''
Write-Rule
Write-Host "谱面：$src" -ForegroundColor Gray
Write-Host ("事件 {0} 个，装饰 {1} 个" -f $events.Count, $decos.Count) -ForegroundColor Gray
Write-Host ("引擎：PowerShell {0}" -f $PSVersionTable.PSVersion) -ForegroundColor DarkGray
Write-Rule

# ---------------- 事件 ----------------
Write-Host ''
Write-Host '【1/2】事件统计' -ForegroundColor Cyan
if ($evStats.Count -eq 0) {
    Write-Host '  （没有事件）' -ForegroundColor DarkGray
}
else {
    Show-Stats -Stats $evStats -Unit '个'
}

$dropEvTypes = @()
if ($DropEvents) {
    # -File 调用时逗号不会被拆成数组，这里统一按分隔符再拆一遍
    $dropEvTypes = @($DropEvents | ForEach-Object { $_ -split '[,;，；\s]+' } | Where-Object { $_ } | Select-Object -Unique)
    Write-Host ("按参数移除事件：{0}" -f ($dropEvTypes -join ', ')) -ForegroundColor DarkYellow
    $unknown = @($dropEvTypes | Where-Object { $_ -notin @($evStats | ForEach-Object { [string]$_.Name }) })
    if ($unknown.Count -gt 0) {
        Write-Host ("  谱面里没有这些事件类型，会被忽略：{0}" -f ($unknown -join ', ')) -ForegroundColor Yellow
        $dropEvTypes = @($dropEvTypes | Where-Object { $_ -notin $unknown })
    }
}
elseif ($evStats.Count -gt 0) {
    Write-Host ''
    Write-Host '要移除哪些事件？输入编号，逗号/空格分隔，支持区间（如 1,2,5 或 3-6）；直接回车 = 不删事件' -ForegroundColor Yellow
    $sel = Read-Host '事件编号'
    $pick = @(ConvertTo-Selection -InputText $sel -Max $evStats.Count)
    if ($pick.Count -gt 0) {
        $dropEvTypes = @($pick | ForEach-Object { $evStats[$_ - 1].Name })
        Write-Host ("将移除事件：{0}" -f ($dropEvTypes -join ', ')) -ForegroundColor DarkYellow
    }
}

# ---------------- 装饰 ----------------
Write-Host ''
Write-Host '【2/2】装饰统计' -ForegroundColor Cyan
if ($decoStats.Count -eq 0) {
    Write-Host '  （没有装饰）' -ForegroundColor DarkGray
}
else {
    Show-Stats -Stats $decoStats -Unit '个'
}

$dropDecoNames = @()
if ($DropDecorations) {
    $dropDecoNames = @($DropDecorations | ForEach-Object { $_ -split '[,;，；\s]+' } | Where-Object { $_ } | Select-Object -Unique)
    Write-Host ("按参数移除装饰：{0}" -f ($dropDecoNames -join ', ')) -ForegroundColor DarkYellow
    $unknown = @($dropDecoNames | Where-Object { $_ -notin @($decoStats | ForEach-Object { [string]$_.Name }) })
    if ($unknown.Count -gt 0) {
        Write-Host ("  谱面里没有这些装饰，会被忽略：{0}" -f ($unknown -join ', ')) -ForegroundColor Yellow
        $dropDecoNames = @($dropDecoNames | Where-Object { $_ -notin $unknown })
    }
}
elseif ($decoStats.Count -gt 0) {
    Write-Host ''
    Write-Host '要移除哪些装饰？输入编号，逗号/空格分隔，支持区间；直接回车 = 不删装饰' -ForegroundColor Yellow
    $sel = Read-Host '装饰编号'
    $pick = @(ConvertTo-Selection -InputText $sel -Max $decoStats.Count)
    if ($pick.Count -gt 0) {
        $dropDecoNames = @($pick | ForEach-Object { $decoStats[$_ - 1].Name })
        Write-Host ("将移除装饰：{0}" -f ($dropDecoNames -join ', ')) -ForegroundColor DarkYellow
    }
}

if ($dropEvTypes.Count -eq 0 -and $dropDecoNames.Count -eq 0) {
    Write-Host ''
    Write-Host '事件和装饰都没有选择，已取消，不生成文件。' -ForegroundColor Yellow
    exit 1
}

# ---------------- 过滤 ----------------
$evPattern = $null
if ($dropEvTypes.Count -gt 0) {
    $evPattern = '(?i)"eventType"\s*:\s*"(' + (($dropEvTypes | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')"'
}
$decoPattern = $null
if ($dropDecoNames.Count -gt 0) {
    $decoPattern = '(?i)"(?:decorationImage|decoration|decText|text)"\s*:\s*"(' + (($dropDecoNames | ForEach-Object { [regex]::Escape($_) }) -join '|') + ')"'
}

$lines = [regex]::Split($text, '\r?\n')
$kept = New-Object System.Collections.Generic.List[string]
$removedEv = 0
$removedDeco = 0
foreach ($line in $lines) {
    $t = $line.Trim()
    if ($t.StartsWith('{') -and ($t.EndsWith('},') -or $t.EndsWith('}'))) {
        if ($evPattern -and ($t -match $evPattern)) { $removedEv++; continue }
        if ($decoPattern -and ($t -match $decoPattern)) { $removedDeco++; continue }
    }
    $kept.Add($line)
}

# 如果数组的最后一个对象被删掉，前一行末尾会残留一个多余逗号
for ($i = 0; $i -lt $kept.Count - 1; $i++) {
    if ($kept[$i].TrimEnd().EndsWith(',') -and $kept[$i + 1].TrimStart().StartsWith(']')) {
        $kept[$i] = $kept[$i].TrimEnd().TrimEnd(',')
    }
}
$newText = ($kept -join $nl)

# 校验：能解析、数量对得上、目标类型已清零
$ok = $false
$newEvents = @()
$newDecos = @()
$checkParse = ConvertFrom-ChartJson -JsonText $newText
if ($checkParse.Ok) {
    $check = $checkParse.Json
    $newEvents = @()
    if ($check.PSObject.Properties['actions']) { $newEvents = @($check.actions) }
    $newDecos = @()
    if ($check.PSObject.Properties['decorations']) { $newDecos = @($check.decorations) }
    $ok = ($newEvents.Count -eq ($events.Count - $removedEv)) -and ($newDecos.Count -eq ($decos.Count - $removedDeco))
    if ($ok -and $dropEvTypes.Count -gt 0) {
        $ok = @($newEvents | Where-Object { $_.eventType -in $dropEvTypes }).Count -eq 0
    }
    if ($ok -and $dropDecoNames.Count -gt 0) {
        $ok = @($newDecos | Where-Object { (Get-DecorationName $_) -in $dropDecoNames }).Count -eq 0
    }
}

if (-not $ok) {
    Write-Host '整行删除校验未通过，改用对象级过滤重新序列化（数值保持不变，格式会被重排）…' -ForegroundColor Yellow
    $keepEvents = @($events | Where-Object { $_.eventType -notin $dropEvTypes })
    $keepDecos = @($decos | Where-Object { (Get-DecorationName $_) -notin $dropDecoNames })
    $removedEv = $events.Count - $keepEvents.Count
    $removedDeco = $decos.Count - $keepDecos.Count
    $json.actions = $keepEvents
    $json.decorations = $keepDecos
    $newText = $json | ConvertTo-Json -Depth 64
    $newEvents = $keepEvents
    $newDecos = $keepDecos
}

# ---------------- 输出 ----------------
$outPath = $Output
if (-not $outPath) {
    $dir = [System.IO.Path]::GetDirectoryName($src)
    $base = [System.IO.Path]::GetFileNameWithoutExtension($src)
    $outPath = Join-Path $dir ($base + '_filtered.adofai')
    $n = 2
    while (Test-Path -LiteralPath $outPath) {
        $outPath = Join-Path $dir ($base + "_filtered$n.adofai")
        $n++
    }
}
$outPath = [System.IO.Path]::GetFullPath($outPath)
if ([string]::Equals($outPath, $src, [System.StringComparison]::OrdinalIgnoreCase)) {
    Write-Host '输出路径和源文件相同，为避免覆盖源谱面已中止。' -ForegroundColor Red
    exit 1
}

$enc = New-Object System.Text.UTF8Encoding($hasBom)
[System.IO.File]::WriteAllText($outPath, $newText, $enc)

# ---------------- 汇总 ----------------
Write-Host ''
Write-Rule
$evDetail = if ($dropEvTypes.Count -gt 0) { '（' + ($dropEvTypes -join '、') + '）' } else { '' }
$decoDetail = if ($dropDecoNames.Count -gt 0) { '（' + ($dropDecoNames -join '、') + '）' } else { '' }
Write-Host ('移除事件 {0} 个{1}' -f $removedEv, $evDetail) -ForegroundColor Green
Write-Host ('移除装饰 {0} 个{1}' -f $removedDeco, $decoDetail) -ForegroundColor Green
Write-Host ('剩余：事件 {0} 个（原 {1}），装饰 {2} 个（原 {3}）' -f $newEvents.Count, $events.Count, $newDecos.Count, $decos.Count)
Write-Host ('输出：{0}' -f $outPath) -ForegroundColor Cyan
Write-Host '源文件未改动。' -ForegroundColor DarkGray

# 提示：RepeatEvents 是按 tag 找目标事件的，目标被删光后这些 RepeatEvents 会空转
$origTags = @($events | ForEach-Object { $_.eventTag } | Where-Object { $_ } | Sort-Object -Unique)
$liveTags = @($newEvents | ForEach-Object { $_.eventTag } | Where-Object { $_ } | Sort-Object -Unique)
$deadBefore = @($events | Where-Object { $_.eventType -eq 'RepeatEvents' -and ($_.tag -notin $origTags) }).Count
$deadAfter = @($newEvents | Where-Object { $_.eventType -eq 'RepeatEvents' -and ($_.tag -notin $liveTags) })
if ($deadAfter.Count -gt $deadBefore) {
    Write-Host ('提示：本次移除让 {0} 条 RepeatEvents 失去目标 tag，它们会空转（不影响播放）。' -f ($deadAfter.Count - $deadBefore)) -ForegroundColor DarkYellow
}
Write-Rule
