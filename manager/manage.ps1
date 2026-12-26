#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Status','Install','Update','Enable','Disable','Uninstall')]
    [string]$Action = 'Status',
    [string]$Game,
    [switch]$CheckOnly,
    [switch]$Details,
    [switch]$Gui,
    [string]$ConfirmHash
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$showDetails = $Details -or $Gui
$actionName = @{
    Install='安装'; Enable='启用'; Disable='停用'; Uninstall='卸载'; Status='检查安装'; Update='更新'
}[$Action]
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
    'garrysmod/shaders/fxc/lilsrc_geometry_vs30.vcs'
    'garrysmod/shaders/fxc/lilsrc_flashlight_ps30.vcs'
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
    if ($showDetails -and [IO.Directory]::Exists($logs)) { Write-Host "着色器日志  $logs" }
    $crashes = Join-Path $root 'crashes'
    if (![IO.Directory]::Exists($crashes)) { return }
    $recent = Get-ChildItem -LiteralPath $crashes -File -Filter '*.dmp' |
        Sort-Object LastWriteTime -Descending | Select-Object -First 3
    $count = 0
    foreach ($dump in $recent) {
        try {
            $summary = Read-CrashSummary $dump.FullName
            if ($summary) {
                $count++
                if ($showDetails) { Write-Host "游戏转储  $($dump.LastWriteTime.ToString('yyyy-MM-dd HH:mm:ss'))  $($dump.Name)  $summary" }
            }
        } catch { Write-Verbose "无法读取转储 $($dump.Name)" }
    }
    if ($count) {
        Write-Host "找到 $count 条游戏崩溃记录。仅凭这些记录无法确定原因。" -ForegroundColor Yellow
        if (!$showDetails) { Write-Host '要查看崩溃时间和出错模块，请在 PowerShell 中运行 .\manage.ps1 -Action Status -Details' }
    }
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
        if ($item.Name -cin $paths -or ($Receipt -and $item.Name -in $paths)) {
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

function Read-Installation([switch]$AfterChange) {
    $script:migrate = $false
    $script:changedFiles = @()
    $script:legacyKeys = @()
    $script:legacyKnown = @{}
    $locations.Clear()
    $hasReceipt = [IO.File]::Exists($receipt)
    $known = if ($hasReceipt) { Read-Hashes $receipt -Receipt } else { $release }
    $script:duplicates = @{}
    $script:duplicateHashes = @{}
    $script:splitCore = $false
    $script:foreignHash = $null
    $script:occupied = $false
    # A standalone installer may have replaced just the shared DLL. A receipt
    # for lilToon never gives us ownership of the replacement.
    $liveDll = Get-SafeFile $root $dll
    if (($hasReceipt -or $Action -in 'Install','Update') -and [IO.File]::Exists($liveDll)) {
        $hash = Get-Digest $liveDll
        if ($hash -ne $known[$dll]) {
            $script:foreignHash = $hash
            $script:occupied = $true
        }
    }
    $preferParked = [IO.File]::Exists((Get-SafeFile $disabled $dll)) -and
        ($occupied -or ![IO.File]::Exists($liveDll))
    foreach ($key in $paths) {
        foreach ($folder in @($root,$disabled)) {
            if ($occupied -and $folder -eq $root -and $key -eq $dll) { continue }
            $path = Get-SafeFile $folder $key
            if (![IO.File]::Exists($path)) { continue }
            if ($locations.ContainsKey($key)) {
                $otherHash = Get-Digest $path
                $keepParked = if ($Action -eq 'Disable') { $true }
                              elseif ($Action -in 'Install','Enable') { $false }
                              else { $preferParked }
                if ($hasReceipt) {
                    if ($current[$key] -eq $known[$key]) { $keepParked = $false }
                    elseif ($otherHash -eq $known[$key]) { $keepParked = $true }
                }
                $duplicates[$key] = if ($keepParked) { $root } else { $disabled }
                $duplicateHashes[$key] = if ($keepParked) { $current[$key] } else { $otherHash }
                if ($keepParked) { $locations[$key] = $disabled; $current[$key] = $otherHash }
                continue
            }
            $locations.Add($key,$folder)
            $current.Add($key,(Get-Digest $path))
        }
    }
    if (!$hasReceipt -and $current.Count -eq 1 -and $locations[$dll] -eq $root -and
        ($Action -eq 'Status' -or ($AfterChange -and $Action -eq 'Uninstall'))) {
        if (!$AfterChange) { Write-Host '检测到未登记的着色器。安装前请先用切换器保存当前版本。' -ForegroundColor Yellow }
        $current.Clear()
        $locations.Clear()
    }
    if (!$current.Count -and !$hasReceipt) {
        return 'Absent'
    }
    if (!$AfterChange -and $duplicates.Count) {
        Write-Warning "发现 $($duplicates.Count) 份重复文件，操作时将覆盖或移除多余副本。"
    }
    if (!$AfterChange -and $occupied) {
        Write-Host '其他着色器正在使用主 DLL，lilToon 当前未生效。停用或卸载 lilToon 会保留当前 DLL。'
    }
    if ($hasReceipt) {
        # Files recorded by an older release but dropped from this one are
        # verified like current files and then removed by any replacing action.
        foreach ($key in @($legacyKnown.Keys)) {
            foreach ($folder in @($root,$disabled)) {
                $path = Get-SafeFile $folder $key
                if (![IO.File]::Exists($path)) { continue }
                if ($locations.ContainsKey($key)) {
                    $otherHash = Get-Digest $path
                    $keepParked = $preferParked
                    $duplicates[$key] = if ($keepParked) { $root } else { $disabled }
                    $duplicateHashes[$key] = if ($keepParked) { $current[$key] } else { $otherHash }
                    if ($keepParked) { $locations[$key] = $disabled; $current[$key] = $otherHash }
                    continue
                }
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
        if (!$base -or $locations[$key] -ne $base) {
            if (!$hasReceipt -and $Action -notin 'Install','Update') { throw "核心位置冲突 $key" }
            $script:splitCore = $true
        }
        if ($current[$key] -ne $known[$key]) {
            # Exact pre-manager and pre-integration status scripts.
            if (!$hasReceipt -and $key -eq "$addon/lua/autorun/client/lilsource_status.lua" -and
                $current[$key] -in @('0dc41d747783e8533f7578bea93fe6d49650de0e1adb487dd278b4d77c4b8e97','7b5e0bd2c0c987ba25b591099dadc4ee4bbede916816bb4d1733e822e8dd8bec')) { continue }
            if (!$hasReceipt -and $Action -notin 'Install','Update') { throw "未登记文件 $key" }
            $script:changedFiles += $key
        }
    }
    $present = @($paths | Where-Object { $locations.ContainsKey($_) }).Count
    $script:migrate = ($present -ne $paths.Count) -or ($legacyKeys.Count -gt 0) -or
        ($changedFiles.Count -gt 0 -and $Action -in 'Enable','Disable')
    if ($hasReceipt -and !$locations.ContainsKey($dll)) { return 'Displaced' }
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
    $replace = ($migrate -and $goal -ne 'Absent') -or ($Action -in @('Install','Update') -and ($different -or $changedFiles.Count -or $Action -eq 'Update'))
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
    foreach ($key in @($duplicates.Keys)) {
        Move-Tracked (Get-SafeFile $duplicates[$key] $key) (Get-SafeFile $work "duplicates/$key") $duplicateHashes[$key]
    }
    if ($takeover) {
        Move-Tracked (Get-SafeFile $root $dll) (Get-SafeFile $work 'before/external-game_shader_dx9.dll') $foreignHash
    }
    if ($state -ne 'Absent' -and ($state -ne $goal -or $replace -or $splitCore)) {
        foreach ($key in @($current.Keys)) {
            if (!$retire -and $locations[$key] -eq $to) { continue }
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
    $after = Read-Installation -AfterChange
    if ($after -ne $goal -or $duplicates.Count -or $splitCore -or ($goal -ne "Absent" -and ($migrate -or ($replace -and $changedFiles.Count)))) { throw '操作后状态核对失败。' }

}

function Show-NextStep([string]$StateName) {
    switch ($StateName) {
        'Enabled' { Write-Host '进入游戏地图后，在控制台输入 lil_status 可确认着色器是否加载。' }
        'Disabled' {
            if ($occupied) { Write-Host '想用 lilToon，请在切换器里选中它，点击“切换并启用”。' }
            else { Write-Host '需要恢复时，双击“02-一键打开.cmd”，不用重新安装。' }
        }
        'Absent' { Write-Host '需要安装时，请先退出游戏和本机服务端，再双击“01-一键安装.cmd”。' }
    }
}

function Show-Problem([string]$Reason) {
    if ($Gui) { Write-Host "操作停止  $Reason" -ForegroundColor Red; return }
    Write-Host "`n${actionName}未完成" -ForegroundColor Red
    $hint = switch -Regex ($Reason) {
        '回退不完整' { $Reason; break }
        '已撤销本次切换' { '已撤销本次操作，原来的文件已恢复。请关闭占用文件的程序，检查游戏目录的写入权限后重试。'; break }
        '完全退出 GMod|另一个管理脚本|尚未安装|另一个着色器正在使用|找不到 64 位 GMod|无法唯一定位' { $Reason; break }
        '清单|安装包|更新包|发布包|管理包|SHA-256|Release 附件' { '安装文件不完整或没有通过校验。请重新下载可信的完整管理包，解压到同一个文件夹后再试。'; break }
        '重复组件|位置冲突|核心不完整|未登记文件' { '发现缺失、重复或无法识别的文件。请先备份改动，再检查游戏目录和停用目录。'; break }
        '路径越界|拒绝链接|目录联接|目标被目录占用' { '文件路径不安全或已被占用。请指定实际的 GarrysMod 文件夹。'; break }
        '拒绝访问|Access is denied|权限' { '没有写入权限。请检查当前用户能否修改游戏目录。'; break }
        '超时|连接|远程|网络|GitHub|timed out|HTTP' { '暂时无法连接更新服务。请检查网络，稍后再试。'; break }
        default { '请核对游戏路径，关闭游戏和本机服务端后重试。' }
    }
    Write-Host $hint
    if ($Reason -ne $hint) {
        if ($showDetails) { Write-Host "详细原因  $Reason" }
        else { Write-Host '如需排查，请在 PowerShell 中用 -Details 查看详细原因。' }
    }
}

try {
    Write-Host "Gmod-lilToon    $actionName" -ForegroundColor Cyan
    $root = Find-GameRoot
    Write-Host "游戏目录    $root"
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
    if (!$packageVersion -and [IO.File]::Exists((Join-Path $dist 'Gmod-lilToon-version.txt'))) {
        $packageVersion = [IO.File]::ReadAllText((Join-Path $dist 'Gmod-lilToon-version.txt')).Trim()
    }
    $locations = @{}
    $current = @{}
    $state = Read-Installation
    $labels = @{ Enabled='已启用'; Disabled='已关闭'; Absent='未安装'; Displaced='主 DLL 已被替换或移除' }
    $different = @($paths | Where-Object { $current[$_] -ne $release[$_] }).Count -gt 0
    $coreCount = @($paths | Where-Object { $locations.ContainsKey($_) }).Count
    $installedLabel = if ($state -eq 'Absent') { '未安装' } elseif ($installedVersion) { $installedVersion } else { '未知版本' }
    $packageLabel = if ($packageVersion) { $packageVersion } else { '未知版本' }
    if ($showDetails) {
        Write-Host "当前状态  $($labels[$state])    已核对 $coreCount 个核心文件"
        if ($current.Count) { Write-Host "DLL SHA-256  $($current[$dll])" }
        Write-Host "安装版本  $installedLabel"
        Write-Host "本地管理包版本  $packageLabel"
    } elseif ($state -eq 'Absent') {
        Write-Host '当前未安装 lilToon。'
    } elseif (!$installedVersion -and $changedFiles.Count) {
        Write-Host '发现已有着色器文件，无法确认它们的版本。' -ForegroundColor Yellow
    } else {
        Write-Host "当前版本    $installedLabel    $($labels[$state])"
    }
    if ($Action -eq 'Install' -and ($different -or $state -ne 'Enabled' -or $migrate)) {
        Write-Host "准备安装并启用 lilToon $packageLabel。"
    }
    if ($legacyKeys.Count) {
        Write-Warning '以下旧版本遗留文件将在安装、更新或切换时移除'
        foreach ($key in $legacyKeys) { Write-Host (Get-SafeFile $locations[$key] $key) }
    }
    $takeover = $occupied -and ($Action -in 'Install','Enable' -or ($Action -eq 'Update' -and $state -ne 'Disabled'))
    if ($takeover) {
        Write-Warning '当前主 DLL 来自其他着色器或已被修改，将直接覆盖，不保留备份。'
    }
    if ($changedFiles.Count -or $takeover) {
        if ($Action -eq 'Status') { Write-Warning '以下文件已修改或来自其他着色器。' }
        else { Write-Warning '以下文件已修改或来自其他着色器，操作时将覆盖或移除，不保留备份。' }
        if ($takeover) { Write-Host (Get-SafeFile $root $dll) }
        foreach ($key in $changedFiles) { Write-Host (Get-SafeFile $locations[$key] $key) }
    }
    $localUpgrade = !$Gui -and ($migrate -or ($changedFiles.Count -and $installedVersion -eq $packageVersion) -or ($different -and $packageVersion -eq '0.0.0-dev' -and $installedVersion -eq '0.0.0-dev'))
    if ($Action -eq 'Update' -and !$localUpgrade) {
        if ($state -eq 'Absent') { throw '尚未安装核心，请先运行一次“一键安装”。' }
        Assert-Idle
        Write-Host '正在检查是否有新版本……'
        $latest = Get-LatestRelease
        $latestVersion = [string]$latest.tag_name
        if ($installedVersion -eq $latestVersion -and !$changedFiles.Count -and !$migrate -and !$duplicates.Count -and !$splitCore) {
            Write-Host "已是最新版本  $latestVersion" -ForegroundColor Green
            exit 0
        }
        if ($installedLabel -eq $latestVersion) {
            Write-Host "将重新安装 $latestVersion，修复缺失或改动的文件。" -ForegroundColor Yellow
        } else {
            Write-Host "发现新版本 $latestVersion，准备更新。" -ForegroundColor Yellow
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
        Write-Host "将使用本地管理包 $packageLabel 修复或更新文件。" -ForegroundColor Yellow
    }
    if ($Action -eq 'Status') {
        if ($state -eq 'Displaced') {
        Write-Host '如需恢复 lilToon，请退出游戏，双击“01-一键安装.cmd”。其他 DLL 将被覆盖。'
        } elseif ($splitCore) {
            Write-Host '文件分布在游戏和停用目录。请退出游戏后重新启用或停用 lilToon，整理已核对的文件。'
        } elseif ($state -ne 'Absent' -and ($migrate -or $changedFiles.Count)) {
            Write-Host "需要检查。找到了 $coreCount 个核心文件，当前管理包包含 $($paths.Count) 个。" -ForegroundColor Yellow
            Write-Host '请先备份自己的改动，再用完整管理包重新安装。'
        } else {
            if ($state -ne 'Absent') { Write-Host "检查通过，$coreCount 个核心文件均与记录一致。" -ForegroundColor Green }
            Show-NextStep $state
        }
        if (!$release.Count -or ![IO.File]::Exists($archive)) { Write-Host '本地安装包不完整。安装前请先完整解压管理包。' -ForegroundColor Yellow }
        elseif ($different -and $current.Count -and !$changedFiles.Count -and !$migrate) {
            if ($installedLabel -eq $packageLabel) {
                Write-Host '本地包和游戏里的版本号相同，但文件内容有差异。游戏里的文件与安装时一致，无需为此重装。'
            } else {
                Write-Host "本地包是 $packageLabel。查看状态不会更换版本。"
            }
        }
        try { Show-ShaderDiagnostics } catch { Write-Verbose "无法读取诊断信息 $_" }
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
        Write-Host "需要先用本地包 $packageLabel 补齐或替换旧版文件。" -ForegroundColor Yellow
    }
    $needsChange = $migrate -or ($Action -eq 'Install' -and ($different -or $changedFiles.Count)) -or $Action -eq 'Update'
    if ($state -eq $goal -and !$needsChange -and !$duplicates.Count -and !$splitCore) {
        Write-Host "lilToon $($labels[$state])，无需重复操作。没有修改游戏文件。" -ForegroundColor Green
        exit 0
    }
    Assert-Idle
    if ($CheckOnly) { Write-Host "预检通过。预期结果为「$($labels[$goal])」。本次没有修改游戏文件。"; exit 0 }
    if ($Action -eq 'Uninstall' -and $changedFiles.Count) {
        $prompt = '卸载将删除上面列出的改动文件，不保留备份。'
        if ($Gui) {
            $items = @($root,$Action,$state,$goal,$packageVersion)
            foreach ($key in ($current.Keys | Sort-Object)) { $items += "$key=$($current[$key])" }
            foreach ($key in ($release.Keys | Sort-Object)) { $items += "$key=$($release[$key])" }
            $sha = [Security.Cryptography.SHA256]::Create()
            try { $token = [BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($items -join "`n")))).Replace('-','') }
            finally { $sha.Dispose() }
            if ($ConfirmHash -ne $token) {
                Write-Host $prompt
                Write-Host "CONFIRM_SHA256=$token"
                exit 2
            }
        } elseif ((Read-Host "$prompt 输入 Y 继续，按回车取消").Trim() -notin 'Y','Yes') {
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
    $result = switch ($goal) {
        'Enabled' { "${actionName}完成。lilToon $installedVersion 已启用，下次启动游戏就会生效。" }
        'Disabled' { "${actionName}完成。lilToon $installedVersion 已关闭，文件已保留。" }
        'Absent' { '卸载完成。已移除游戏里的 lilToon，模型和切换器版本库未改动。' }
    }
    Write-Host "`n$result" -ForegroundColor Green
    if ($goal -ne 'Absent') { Show-NextStep $goal }
} catch {
    Show-Problem $_.Exception.Message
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
