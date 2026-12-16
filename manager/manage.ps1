#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Status','Install','Update','Enable','Disable','Uninstall')]
    [string]$Action = 'Status',
    [string]$Game,
    [switch]$CheckOnly
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($Host.Name -eq 'ConsoleHost') { [Console]::OutputEncoding = [Text.UTF8Encoding]::new($false) }
$installedVersion = ''
$packageVersion = ''
$updateTemp = $null
$versionFile = Join-Path $PSScriptRoot 'Gmod-lilToon-version.txt'
if ([IO.File]::Exists($versionFile)) { $packageVersion = [IO.File]::ReadAllText($versionFile).Trim() }
$addon = 'garrysmod/addons/lilsource_core'
$dll = 'bin/win64/game_shader_dx9.dll'
# This allowlist is independent of the archive and receipts. Never accept extra paths.
$paths = @(
    $dll
    'garrysmod/shaders/fxc/lilsrc_model_vs30.vcs'
    'garrysmod/shaders/fxc/lilsrc_surface_ps30.vcs'
    "$addon/README_使用说明.md"
    "$addon/LICENSE"
    "$addon/LICENSE-lilToon.txt"
    "$addon/LICENSE-Valve-SDK.txt"
    "$addon/lua/autorun/client/lilsource_status.lua"
    "$addon/Gmod-lilToon-version.txt"
    foreach ($name in 'demo','surface_demo','layers_demo','style_demo','joint_demo','multi_demo','coverage_demo','prepass_demo') {
        "$addon/materials/lilsource/$name.vmt"
    }
    foreach ($name in 'bands','flow','shade','orbit','cap','mask','surface','weave') {
        "$addon/materials/lilsource/$name.vtf"
    }
)


# Read only exception and module metadata from the local Windows minidump.
# Do not load modules from the dump or read stack/process memory.
function Read-CrashSummary([string]$File) {
    $stream = [IO.File]::Open($File, 'Open', 'Read', 'ReadWrite')
    try {
        $reader = [IO.BinaryReader]::new($stream)
        if ($reader.ReadUInt32() -ne 0x504d444d) { return }
        $stream.Position = 8
        $count = $reader.ReadUInt32()
        $directory = [long]$reader.ReadUInt32()
        if ($count -gt 256 -or $directory + 12 * $count -gt $stream.Length) { return }
        $stream.Position = $directory
        $modules = $fault = 0
        for ($i = 0; $i -lt $count; $i++) {
            $kind = $reader.ReadUInt32()
            $length = [long]$reader.ReadUInt32()
            $offset = [long]$reader.ReadUInt32()
            if ($offset + $length -gt $stream.Length) { continue }
            if ($kind -eq 6 -and $length -ge 56) { $fault = $offset }
            if ($kind -eq 4 -and $length -ge 4) { $modules = $offset; $moduleBytes = $length }
        }
        if (!$fault) { return }
        $stream.Position = $fault
        $thread = $reader.ReadUInt32()
        $stream.Position = $fault + 8
        $code = '0x{0:X8}' -f $reader.ReadUInt32()
        $stream.Position = $fault + 24
        $address = $reader.ReadUInt64()
        $access = ''
        if ($code -in '0xC0000005','0xC0000006' -and $reader.ReadUInt32() -ge 2) {
            $stream.Position = $fault + 40
            $operation = $reader.ReadUInt64()
            $target = $reader.ReadUInt64()
            $access = switch ($operation) { 0 {'read'} 1 {'write'} 8 {'execute'} default {'unknown'} }
            if ($target -lt 65536) { $access += ' 0x{0:x}' -f $target }
        }
        $location = 'unknown'
        if ($modules) {
            $stream.Position = $modules
            $total = $reader.ReadUInt32()
            # MINIDUMP_MODULE is 108 bytes, including on x64.
            if ($total -le 4096 -and 4 + 108 * $total -le $moduleBytes) {
                for ($j = 0; $j -lt $total; $j++) {
                    $start = $modules + 4 + 108 * $j
                    $stream.Position = $start
                    $base = $reader.ReadUInt64()
                    $size = $reader.ReadUInt32()
                    if ($address -lt $base -or $address - $base -ge $size) { continue }
                    $stream.Position = $start + 16
                    $stamp = $reader.ReadUInt32()
                    $stream.Position = $reader.ReadUInt32()
                    $bytes = $reader.ReadUInt32()
                    if (!$bytes -or $bytes % 2 -or $bytes -gt 4096 -or $stream.Position + $bytes -gt $stream.Length) { break }
                    $path = [Text.Encoding]::Unicode.GetString($reader.ReadBytes($bytes))
                    $name = [IO.Path]::GetFileName($path) -replace '[^\w.-]', '_'
                    $location = '{0}+0x{1:x} stamp=0x{2:x}' -f $name, ($address - $base), $stamp
                    break
                }
            }
        }
        return "$code $location $access tid=$thread"
    } finally {
        $stream.Dispose()
    }
}

function Show-ShaderDiagnostics {
    $logs = Join-Path $root 'liltoon_logs'
    if ([IO.Directory]::Exists($logs)) { Write-Host "着色器日志  $logs" }
    $crashes = Join-Path $root 'crashes'
    if (![IO.Directory]::Exists($crashes)) { return }
    $recent = Get-ChildItem -LiteralPath $crashes -File -Filter '*.dmp' |
        Sort-Object LastWriteTime -Descending | Select-Object -First 3
    foreach ($dump in $recent) {
        try {
            $summary = Read-CrashSummary $dump.FullName
            if ($summary) {
                Write-Host "游戏转储  $($dump.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))  $($dump.Name)  $summary"
            }
        } catch { Write-Verbose "无法读取转储 $($dump.Name)" }
    }
    if ($recent) { Write-Host '游戏转储可能来自其他版本或插件，请按时间核对日志。' }
}

function Test-GameRoot([string]$Folder) {
    # Use filesystem APIs here: Join-Path resolves PowerShell drives and throws
    # when Steam has a stale library entry for a drive that is no longer present.
    if (!$Folder -or ![IO.File]::Exists([IO.Path]::Combine($Folder, 'garrysmod/gameinfo.txt'))) {
        return $false
    }
    foreach ($exe in @('gmod_win64.exe','bin/win64/gmod.exe','bin/win64/gmod_win64.exe')) {
        if ([IO.File]::Exists([IO.Path]::Combine($Folder, $exe))) { return $true }
    }
    return $false
}

function Find-GameRoot {
    $explicit = if ($Game) { $Game } elseif ($env:LILSOURCE_GAME) { $env:LILSOURCE_GAME }
    if ($explicit) {
        if (!(Test-GameRoot $explicit)) { throw "找不到 64 位 GMod，检查游戏根目录 $explicit" }
        return (Get-Item -LiteralPath $explicit).FullName
    }
    for ($p = Get-Item -LiteralPath $PSScriptRoot; $null -ne $p; $p = $p.Parent) {
        if (Test-GameRoot $p.FullName) { return $p.FullName }
    }
    $steam = Get-ItemPropertyValue -Path 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction SilentlyContinue
    $games = @()
    if ($steam) {
        $libs = @($steam)
        $vdf = [IO.Path]::Combine($steam, 'steamapps/libraryfolders.vdf')
        if ([IO.File]::Exists($vdf)) {
            foreach ($line in [IO.File]::ReadLines($vdf)) {
                if ($line -match '^\s*"path"\s*"([^"]+)"') { $libs += $Matches[1].Replace('\\','\') }
            }
        }
        $games = @($libs | ForEach-Object {
            $folder = [IO.Path]::Combine($_, 'steamapps/common/GarrysMod')
            if (Test-GameRoot $folder) { (Get-Item -LiteralPath $folder).FullName }
        } | Sort-Object -Unique)
    }
    if ($games.Count -ne 1) { throw '无法唯一定位游戏。请将 GarrysMod 文件夹拖到对应的 CMD 上，或指定 -Game。' }
    return $games[0]
}

function Get-SafeFile([string]$Base, [string]$Key) {
    $path = [IO.Path]::GetFullPath((Join-Path $Base $Key))
    if (!$path.StartsWith("$root\",[StringComparison]::OrdinalIgnoreCase)) { throw "路径越界 $path" }
    for ($p = $path; $p -ne $root; $p = [IO.Path]::GetDirectoryName($p)) {
        try { $attrs = [IO.File]::GetAttributes($p) }
        catch [IO.FileNotFoundException], [IO.DirectoryNotFoundException] { continue }
        if ($attrs -band [IO.FileAttributes]::ReparsePoint) { throw "拒绝链接或目录联接 $p" }
        if (($p -eq $path) -and ($attrs -band [IO.FileAttributes]::Directory)) { throw "目标被目录占用 $p" }
    }
    return $path
}

function Get-Digest([string]$File) {
    $stream = [IO.File]::OpenRead($File)
    $sha = [Security.Cryptography.SHA256]::Create()
    try { return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant() }
    finally { $stream.Dispose(); $sha.Dispose() }
}

function Test-LegacyPath([string]$Key) {
    # Receipts from older releases may list files this release no longer ships.
    # Only accept safe relative paths under locations this project manages.
    if (!$Key -or $Key -cnotmatch '^[A-Za-z0-9_./\-一-鿿]+$' -or
        $Key.StartsWith('/') -or $Key.Contains('//')) { return $false }
    foreach ($part in $Key.Split('/')) {
        if (!$part -or $part -eq '.' -or $part -eq '..') { return $false }
    }
    return ($Key -clike "$addon/*") -or ($Key -clike 'garrysmod/shaders/fxc/lilsrc_*.vcs') -or
        ($Key -clike 'garrysmod/addons/liltoon_material_runtime/*') -or
        ($Key -clike 'garrysmod/addons/liltoon_runtime/*') -or
        ($Key -clike 'garrysmod/lua/liltoon/*') -or
        ($Key -cmatch '^garrysmod/lua/bin/[^/]*liltoon[^/]*$')
}

function Read-Hashes([string]$File, [switch]$Receipt) {
    $data = [IO.File]::ReadAllText($File) | ConvertFrom-Json
    if ($data.PSObject.Properties['files']) {
        $script:installedVersion = [string]$data.version
        $data = $data.files
    }
    $map = @{}
    $obsolete = @{}
    foreach ($item in $data.PSObject.Properties) {
        if ($item.Value -notmatch '^[0-9a-f]{64}$') {
            throw "清单包含未知路径或无效散列 $($item.Name) $File"
        }
        if ($item.Name -cin $paths) {
            $map.Add($item.Name,$item.Value)
        } elseif ($Receipt -and (Test-LegacyPath $item.Name)) {
            $obsolete.Add($item.Name,$item.Value)
        } else {
            throw "清单包含未知路径或无效散列 $($item.Name) $File"
        }
    }
    if ($Receipt) {
        $script:legacyKnown = $obsolete
    } elseif ($map.Count -ne $paths.Count) {
        throw "清单不完整 $File"
    }
    return $map
}

function Get-LatestRelease {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ 'User-Agent'='Gmod-lilToon-Updater'; 'Accept'='application/vnd.github+json' }
    $release = Invoke-RestMethod -Uri 'https://api.github.com/repos/SHOOTING-STAR-C/Gmod-lilToon/releases/latest' -Headers $headers -TimeoutSec 20
    if ($release.draft -or $release.prerelease -or $release.tag_name -notmatch '^v\d+\.\d+\.\d+$') {
        throw 'GitHub 返回了无效的稳定版 Release 信息。'
    }
    return $release
}

function Get-ReleaseAsset($Release, [string]$Name) {
    $foundAssets = @($Release.assets | Where-Object { $_.name -eq $Name -and $_.state -eq 'uploaded' })
    if ($foundAssets.Count -ne 1) { throw "Release 缺少唯一的 $Name 附件。" }
    $uri = [Uri]$foundAssets[0].browser_download_url
    if (!$uri.IsAbsoluteUri -or $uri.Scheme -ne 'https' -or $uri.Host -ne 'github.com' -or
        $uri.AbsolutePath -notmatch '^/SHOOTING-STAR-C/Gmod-lilToon/releases/download/') {
        throw "Release 附件地址无效：$Name"
    }
    return $foundAssets[0]
}

function Download-UpdatePayload($Release) {
    $script:updateTemp = Join-Path ([IO.Path]::GetTempPath()) ('Gmod-lilToon-update-' + [guid]::NewGuid().ToString('N'))
    [void][IO.Directory]::CreateDirectory($script:updateTemp)
    $zipAsset = Get-ReleaseAsset $Release 'Gmod-lilToon-setup.zip'
    $hashAsset = Get-ReleaseAsset $Release 'Gmod-lilToon-setup.sha256'
    if ($zipAsset.size -le 0 -or $zipAsset.size -gt 64MB) { throw '管理包大小超出允许范围。' }
    $zipPath = Join-Path $script:updateTemp 'Gmod-lilToon-setup.zip'
    $hashPath = Join-Path $script:updateTemp 'Gmod-lilToon-setup.sha256'
    Invoke-WebRequest -Uri $hashAsset.browser_download_url -UserAgent 'Gmod-lilToon-Updater' -OutFile $hashPath -UseBasicParsing -TimeoutSec 120
    $hashText = [IO.File]::ReadAllText($hashPath).Trim()
    if ($hashText -notmatch '^([0-9a-fA-F]{64})\s+\*?Gmod-lilToon-setup\.zip$') { throw 'SHA-256 文件格式无效。' }
    $expectedHash = $Matches[1].ToLowerInvariant()
    Invoke-WebRequest -Uri $zipAsset.browser_download_url -UserAgent 'Gmod-lilToon-Updater' -OutFile $zipPath -UseBasicParsing -TimeoutSec 180
    if ((Get-Digest $zipPath) -ne $expectedHash) { throw '下载的管理包 SHA-256 不符。' }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $outer = [IO.Compression.ZipFile]::OpenRead($zipPath)
    try {
        $size = 0L
        $entries = @{}
        foreach ($entry in $outer.Entries) {
            $size += $entry.Length
            if ($size -gt 256MB -or !$entry.FullName -or $entry.FullName -match '[/\\]' -or
                $entry.FullName -in @('.','..') -or $entries.ContainsKey($entry.FullName)) {
                throw "管理包内容异常：$($entry.FullName)"
            }
            $entries.Add($entry.FullName,$entry)
        }
        foreach ($name in @('Gmod-lilToon-core.zip','Gmod-lilToon-core.sha256.json')) {
            if (!$entries.ContainsKey($name)) { throw "管理包缺少 $name。" }
            $input = $entries[$name].Open()
            $output = [IO.File]::Create((Join-Path $script:updateTemp $name))
            try { $input.CopyTo($output) } finally { $output.Dispose(); $input.Dispose() }
        }
    } finally { $outer.Dispose() }
    return $script:updateTemp
}

function Assert-Idle {
    if (Get-Process -Name gmod,gmod_win64,hl2,srcds,gmod_mcore -ErrorAction SilentlyContinue) {
        throw '请先保存并完全退出 GMod 和本机服务端。脚本不会关闭游戏。'
    }
}

function Read-Installation {
    $script:migrate = $false
    $script:changedFiles = @()
    $script:legacyKeys = @()
    $script:legacyKnown = @{}
    $locations.Clear()
    foreach ($key in $paths) {
        foreach ($folder in @($root,$disabled)) {
            $path = Get-SafeFile $folder $key
            if (![IO.File]::Exists($path)) { continue }
            if ($locations.ContainsKey($key)) { throw "启用和停用目录存在重复组件 $key" }
            $locations.Add($key,$folder)
            $current.Add($key,(Get-Digest $path))
        }
    }
    $hasReceipt = [IO.File]::Exists($receipt)
    if (!$current.Count -and !$hasReceipt) {
        return 'Absent'
    }
    $known = if ($hasReceipt) { Read-Hashes $receipt -Receipt } else { $release }
    if ($hasReceipt) {
        # Files recorded by an older release but dropped from this one are
        # verified like current files and then removed by any replacing action.
        foreach ($key in @($legacyKnown.Keys)) {
            foreach ($folder in @($root,$disabled)) {
                $path = Get-SafeFile $folder $key
                if (![IO.File]::Exists($path)) { continue }
                if ($locations.ContainsKey($key)) { throw "启用和停用目录存在重复组件 $key" }
                $locations.Add($key,$folder)
                $current.Add($key,(Get-Digest $path))
                if ($current[$key] -ne $legacyKnown[$key]) { $script:changedFiles += $key }
                $script:legacyKeys += $key
            }
        }
    }
    $base = $locations[$dll]
    if ($hasReceipt -and !$base) {
        foreach ($key in $paths) { if ($locations.ContainsKey($key)) { $base = $locations[$key]; break } }
    }
    if ($hasReceipt -and !$base) { $base = $root }
    $classic = !$hasReceipt -and $base -and !$locations.ContainsKey("$addon/LICENSE") -and !$locations.ContainsKey("$addon/Gmod-lilToon-version.txt")
    foreach ($key in $paths) {
        if ($classic -and $key -in @("$addon/LICENSE","$addon/Gmod-lilToon-version.txt")) { continue }
        if (!$locations.ContainsKey($key)) {
            if ($hasReceipt -or $Action -in 'Install','Update') { continue }
            throw "核心不完整或冲突 $key"
        }
        if (!$base -and $Action -in 'Install','Update') { $base = $locations[$key] }
        if (!$base -or $locations[$key] -ne $base) { throw "核心位置冲突 $key" }
        if ($current[$key] -ne $known[$key]) {
            # Exact pre-manager and pre-integration status scripts.
            if (!$hasReceipt -and $key -eq "$addon/lua/autorun/client/lilsource_status.lua" -and
                $current[$key] -in @('0dc41d747783e8533f7578bea93fe6d49650de0e1adb487dd278b4d77c4b8e97','7b5e0bd2c0c987ba25b591099dadc4ee4bbede916816bb4d1733e822e8dd8bec')) { continue }
            if (!$hasReceipt -and $Action -notin 'Install','Update') { throw "未登记文件 $key" }
            $script:changedFiles += $key
        }
    }
    $present = @($paths | Where-Object { $locations.ContainsKey($_) }).Count
    $script:migrate = ($present -ne $paths.Count) -or ($legacyKeys.Count -gt 0)
    if ($base -eq $disabled) { return 'Disabled' }
    return 'Enabled'
}

function Read-Archive {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::OpenRead($archive)
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        $data = @{}
        $size = 0
        foreach ($entry in $zip.Entries) {
            $key = $entry.FullName
            $size += $entry.Length
            if ($size -gt 256MB -or $key -cnotin $paths -or $data.ContainsKey($key)) {
                throw "安装包条目异常 $key"
            }
            $stream = $entry.Open()
            $buffer = [IO.MemoryStream]::new()
            try {
                $stream.CopyTo($buffer)
                $bytes = $buffer.ToArray()
            } finally { $buffer.Dispose(); $stream.Dispose() }
            $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace('-','')
            if ($hash -ne $release[$key]) { throw "安装包 SHA-256 不符 $key" }
            $data.Add($key,$bytes)
        }
        if ($data.Count -ne $paths.Count) { throw '安装包缺少组件。' }
        return $data
    } finally { $sha.Dispose(); $zip.Dispose() }
}

function Write-NewFile([string]$File, [byte[]]$Bytes) {
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($File))
    $handle = [IO.File]::Open($File, 'CreateNew', 'Write', 'None')
    try { $handle.Write($Bytes,0,$Bytes.Length) } finally { $handle.Dispose() }
}

function Move-Tracked([string]$Source, [string]$Target, [string]$Expected) {
    if ((Get-Digest $Source) -ne $Expected) { throw "切换前文件已变化 $Source" }
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($Target))
    [IO.File]::Move($Source,$Target)
    $undo.Push(@($Target,$Source,$Expected))
}

function Save-Receipt([string]$File, $Value, [string]$Name, $OldHash) {
    $temp = Get-SafeFile $work "new/$Name"
    $json = ConvertTo-Json -InputObject $Value -Depth 12
    Write-NewFile $temp ([Text.Encoding]::UTF8.GetBytes($json))
    if ($OldHash) { Move-Tracked $File (Get-SafeFile $work "before/$Name") $OldHash }
    Move-Tracked $temp $File (Get-Digest $temp)
}

function Invoke-Change {
    $to = if ($goal -eq 'Disabled') { $disabled } else { $root }
    $replace = ($migrate -and $goal -ne 'Absent') -or ($Action -in @('Install','Update') -and ($different -or $Action -eq 'Update'))
    $retire = $replace -or $goal -eq 'Absent'
    $prior = if ([IO.File]::Exists($receipt)) { Get-Digest $receipt }
    if ($replace) {
        foreach ($key in $paths) {
            $staged = Get-SafeFile $work "new/$key"
            Write-NewFile $staged $content[$key]
            if ((Get-Digest $staged) -ne $release[$key]) { throw "暂存校验失败 $key" }
        }
    }
    Assert-Idle
    if ($state -ne 'Absent' -and ($state -ne $goal -or $replace)) {
        foreach ($key in @($current.Keys)) {
            $target = if ($retire) { Get-SafeFile $work "before/$key" } else { Get-SafeFile $to $key }
            Move-Tracked (Get-SafeFile $locations[$key] $key) $target $current[$key]
        }
    }
    if ($replace) {
        # Make the native DLL visible only after its matching programs are in place.
        foreach ($key in @($paths[1..($paths.Count-1)]) + $dll) {
            Move-Tracked (Get-SafeFile $work "new/$key") (Get-SafeFile $to $key) $release[$key]
        }
    }
    if ($goal -eq 'Absent') {
        if ($prior) { Move-Tracked $receipt (Get-SafeFile $work 'before/installed.json') $prior }
    } elseif ($replace -or !$prior) {
        $hashes = if ($replace) { $release } else { $current }
        Save-Receipt $receipt @{ version=$packageVersion; files=$hashes } 'installed.json' $prior
    }
    $current.Clear()
    $after = Read-Installation
    if ($after -ne $goal -or ($goal -ne "Absent" -and ($migrate -or ($replace -and $changedFiles.Count)))) { throw '操作后状态核对失败。' }

}

try {
    $root = Find-GameRoot
    Write-Host "Gmod-lilToon    $root"
    if ((Get-Item -LiteralPath $root -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw '请指定实际游戏目录，避免通过目录联接操作。'
    }
    $mutex = [Threading.Mutex]::new($false,'Local\Gmod-lilToon-Setup')
    try { $held = $mutex.WaitOne(0) } catch [Threading.AbandonedMutexException] { $held = $true }
    if (!$held) { throw '另一个管理脚本正在运行，请稍后再试。' }
    $store = Join-Path $root 'artifacts/Gmod-lilToon'
    $receipt = Get-SafeFile $store 'installed.json'
    $disabled = Join-Path $store 'disabled'
    $work = Join-Path $store ("transactions/" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff') + '-' + [guid]::NewGuid().ToString('N').Substring(0,8))
    $dist = if (Test-Path -LiteralPath (Join-Path $PSScriptRoot 'Gmod-lilToon-core.sha256.json')) {
        $PSScriptRoot
    } else { Join-Path $PSScriptRoot '../build/dist' }
    $archive = Join-Path $dist 'Gmod-lilToon-core.zip'
    $manifest = Join-Path $dist 'Gmod-lilToon-core.sha256.json'
    $release = if ([IO.File]::Exists($manifest)) { Read-Hashes $manifest } else { @{} }
    $locations = @{}
    $current = @{}
    $state = Read-Installation
    $labels = @{ Enabled='已启用'; Disabled='已关闭'; Absent='未安装' }
    $different = @($paths | Where-Object { $current[$_] -ne $release[$_] }).Count -gt 0
    $coreCount = @($paths | Where-Object { $locations.ContainsKey($_) }).Count
    $installedLabel = if ($state -eq 'Absent') { '未安装' } elseif ($installedVersion) { $installedVersion } else { '未知版本' }
    $packageLabel = if ($packageVersion) { $packageVersion } else { '未知版本' }
    Write-Host "当前状态  $($labels[$state])    已核对 $coreCount 个核心文件"
    if ($current.Count) { Write-Host "DLL SHA-256  $($current[$dll])" }
    Write-Host "安装版本  $installedLabel"
    if ($packageVersion -or [IO.File]::Exists($manifest)) { Write-Host "本地管理包版本  $packageLabel" }
    if ($Action -eq 'Install') {
        $same = if ($installedLabel -eq $packageLabel) { '（同版本）' } else { '' }
        Write-Host "版本变更  $installedLabel -> $packageLabel$same" -ForegroundColor Yellow
    }
    if ($legacyKeys.Count) {
        Write-Warning '以下旧版本遗留文件将在安装、更新或切换时移除'
        foreach ($key in $legacyKeys) { Write-Host (Get-SafeFile $locations[$key] $key) }
    }
    if ($changedFiles.Count) {
        Write-Warning '以下文件已修改或与发行包不匹配'
        foreach ($key in $changedFiles) { Write-Host (Get-SafeFile $locations[$key] $key) }
    }
    $localUpgrade = $migrate -or ($changedFiles.Count -and $installedVersion -eq $packageVersion) -or ($different -and $packageVersion -eq '0.0.0-dev' -and $installedVersion -eq '0.0.0-dev')
    if ($Action -eq 'Update' -and !$localUpgrade) {
        if ($state -eq 'Absent') { throw '尚未安装核心，请先运行一次“一键安装”。' }
        Assert-Idle
        $latest = Get-LatestRelease
        $latestVersion = [string]$latest.tag_name
        if ($installedVersion -eq $latestVersion -and !$changedFiles.Count) {
            Write-Host "已是最新版本  $latestVersion" -ForegroundColor Green
            exit 0
        }
        if ($installedLabel -eq $latestVersion) {
            Write-Host "将重新安装当前版本  $installedLabel -> $latestVersion" -ForegroundColor Yellow
        } else {
            Write-Host "发现可用更新  $installedLabel -> $latestVersion" -ForegroundColor Yellow
        }
        if ($packageVersion -ne $latestVersion -or !$release.Count -or ![IO.File]::Exists($archive)) {
            Write-Host '正在下载并校验管理包……'
            $dist = Download-UpdatePayload $latest
            $archive = Join-Path $dist 'Gmod-lilToon-core.zip'
            $manifest = Join-Path $dist 'Gmod-lilToon-core.sha256.json'
            $release = Read-Hashes $manifest
            $packageVersion = $latestVersion
            $different = @($paths | Where-Object { $current[$_] -ne $release[$_] }).Count -gt 0
        }
    } elseif ($Action -eq 'Update') {
        $same = if ($installedLabel -eq $packageLabel) { '（同版本）' } else { '' }
        Write-Host "版本变更  $installedLabel -> $packageLabel$same" -ForegroundColor Yellow
    }
    if ($Action -eq 'Status') {
        try { Show-ShaderDiagnostics } catch { Write-Verbose "无法读取诊断信息 $_" }
        if (!$release.Count -or ![IO.File]::Exists($archive)) { Write-Warning '没有本地发布包。安装前请先解压完整管理包。' }
        elseif ($different -and $current.Count) { Write-Host '本地发布包版本不同。执行安装可切换版本。' }
        else { Write-Host '本地发布清单可用。' }
        if ($state -eq 'Enabled') { Write-Host '启动游戏进入地图后，可在控制台输入 lil_status。' }
        exit 0
    }
    $goal = switch ($Action) {
        'Install' {
            if (!$release.Count -or ![IO.File]::Exists($archive)) { throw '找不到完整发布包，请重新解压管理包或运行 tools/package_core.py。' }
            $content = Read-Archive
            'Enabled'
        }
        'Update' {
            if (!$release.Count -or ![IO.File]::Exists($archive)) { throw '更新包不完整，未修改游戏文件。' }
            $content = Read-Archive
            if ($state -eq 'Disabled') { 'Disabled' } else { 'Enabled' }
        }
        'Enable' { 'Enabled' }
        'Disable' { 'Disabled' }
        'Uninstall' { 'Absent' }
    }
    if ($state -eq 'Absent' -and $Action -in 'Enable','Disable') { throw '尚未安装，请先运行“一键安装”。' }
    if ($migrate -and $Action -in 'Enable','Disable') {
        $content = Read-Archive
        $same = if ($installedLabel -eq $packageLabel) { '（同版本）' } else { '' }
        Write-Host "版本变更  $installedLabel -> $packageLabel$same" -ForegroundColor Yellow
    }
    $needsChange = $migrate -or ($Action -eq 'Install' -and $different) -or $Action -eq 'Update'
    if ($state -eq $goal -and !$needsChange) {
        Write-Host '已处于目标状态，无需修改。'
        exit 0
    }
    Assert-Idle
    if ($CheckOnly) { Write-Host "预检通过，目标状态为 $($labels[$goal])。没有写入游戏目录。"; exit 0 }
    $overwrite = $migrate -or $Action -in 'Install','Update','Uninstall'
    if ($changedFiles.Count -and $overwrite) {
        $verb = if ($goal -eq 'Absent') { '删除' } else { '覆盖' }
        $answer = Read-Host "将$verb 上面列出的文件，不保留备份。输入 Y 确认，直接回车取消"
        if ($answer.Trim() -notin 'Y','Yes') {
            Write-Host '已取消，没有修改游戏文件。'
            exit 0
        }
    }
    $script:cleanupWork = $true
    $undo = [Collections.Stack]::new()
    try {
        Invoke-Change
    } catch {
        $reason = $_.Exception.Message
        $failed = $false
        while ($undo.Count) {
            $entry = $undo.Pop()
            try {
                if ((Get-Digest $entry[0]) -ne $entry[2]) { throw "文件发生变化 $($entry[0])" }
                [IO.File]::Move($entry[0],$entry[1])
            } catch { $failed = $true; Write-Warning $_.Exception.Message }
        }
        if ($failed) { $script:cleanupWork = $false; throw "回退不完整。请勿启动游戏，核对 $work 和 $disabled。$reason" }
        throw "未完成，已撤销本次切换。$reason"
    }
    Write-Host "完成  $($labels[$goal])" -ForegroundColor Green
    if ($goal -eq 'Enabled') { Write-Host '启动游戏进入地图后，可在控制台输入 lil_status。' }
} catch {
    Write-Host "操作停止  $($_.Exception.Message)" -ForegroundColor Red
    exit 1
} finally {
    if ((Get-Variable -Name cleanupWork -Scope Script -ErrorAction SilentlyContinue) -and $cleanupWork -and [IO.Directory]::Exists($work)) {
        try {
            $leaf = [IO.Path]::GetFileName($work)
            $safe = [IO.Path]::GetDirectoryName((Get-SafeFile $store "transactions/$leaf/.cleanup"))
            if ($safe -ne [IO.Path]::GetFullPath($work) -or $leaf -notmatch '^\d{8}-\d{6}-\d{3}-[0-9a-f]{8}$') { throw '临时路径异常' }
            Remove-Item -LiteralPath $safe -Recurse -Force -ErrorAction Stop
        } catch { Write-Warning "无法清理本次临时目录 $work" }
    }
    if ($updateTemp -and [IO.Directory]::Exists($updateTemp)) {
        try {
            $tempPath = [IO.Path]::GetFullPath($updateTemp)
            $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
            if ($tempPath.StartsWith($tempRoot,[StringComparison]::OrdinalIgnoreCase)) {
                Remove-Item -LiteralPath $tempPath -Recurse -Force
            }
        } catch { Write-Warning "无法清理临时更新目录 $updateTemp" }
    }
    if ((Get-Variable -Name held -ErrorAction SilentlyContinue) -and $held) { $mutex.ReleaseMutex(); $mutex.Dispose() }
}
