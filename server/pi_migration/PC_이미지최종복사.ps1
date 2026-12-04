param([string]$SourceDirectory = '')
$ErrorActionPreference = 'Stop'
# PC API/검사 프로그램 저장을 멈춘 뒤 실행한다. 원본 파일을 변경하거나 삭제하지 않는다.
$bundleRoot = (Resolve-Path -LiteralPath $PSScriptRoot).Path
if ([string]::IsNullOrWhiteSpace($SourceDirectory)) {
    $hint = Join-Path $bundleRoot 'image-source.local.txt'
    if (-not (Test-Path -LiteralPath $hint)) { throw 'Specify -SourceDirectory or use build_usb_bundle.ps1 first.' }
    $SourceDirectory = (Get-Content -LiteralPath $hint -Raw -Encoding UTF8).Trim()
}
$sourceRoot = (Resolve-Path -LiteralPath $SourceDirectory).Path
$imageRoot = Join-Path $bundleRoot 'payload/images'
if (-not $imageRoot.StartsWith($bundleRoot + [IO.Path]::DirectorySeparatorChar)) { throw 'Unexpected image destination' }
New-Item -ItemType Directory -Path $imageRoot -Force | Out-Null
$sourceFiles = @(Get-ChildItem -LiteralPath $sourceRoot -Recurse -File)
$copied = 0
foreach ($file in $sourceFiles) {
    if ($file.Extension -ne '.png') { continue }
    $currentPath = $file.FullName
    while ($currentPath -and $currentPath.Length -ge $sourceRoot.Length) {
        if ((Get-Item -LiteralPath $currentPath).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Image source contains a link' }
        $currentPath = Split-Path -Parent $currentPath
    }
    $relative = $file.FullName.Substring($sourceRoot.Length).TrimStart([char[]]@([char]92,[char]47))
    $destination = Join-Path $imageRoot $relative
    $before = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    if (Test-Path -LiteralPath $destination) {
        if ((Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $before) {
            throw "Existing image differs; original preserved: $relative"
        }
    } else {
        New-Item -ItemType Directory -Path (Split-Path -Parent $destination) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $destination
        $copied++
    }
    if ((Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash -ne $before -or
        (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash -ne $before) {
        throw 'Image changed while copying. Stop inspection/API writes, then check the source.'
    }
}
$snapshot = [ordered]@{
    copied_at_utc = [DateTime]::UtcNow.ToString('o')
    png_files = @(Get-ChildItem -LiteralPath $imageRoot -Recurse -File -Filter '*.png').Count
    new_files = $copied
    note = 'File snapshot only. No DB export or DB changes. Final copy requires stopped writers.'
}
$snapshot | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $bundleRoot 'image-snapshot.json') -Encoding UTF8
# USB 복사 후 누락/손상을 확인하도록 모든 동봉 파일의 목록과 SHA256을 다시 만든다.
$hashes = [ordered]@{}
foreach ($file in @(Get-ChildItem -LiteralPath $bundleRoot -Recurse -File | Sort-Object FullName)) {
    $relative = $file.FullName.Substring($bundleRoot.Length).TrimStart([char[]]@([char]92,[char]47)).Replace([char]92,[char]47)
    if ($relative -eq 'manifest.json' -or $relative -match '(^|/)(__pycache__|[.]pytest_cache)(/|$)') { continue }
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw 'Bundle contains a link' }
    $hashes[$relative] = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
}
[ordered]@{ bundle_id='pi-migration-20261024'; files=$hashes } | ConvertTo-Json -Depth 5 |
    Set-Content -LiteralPath (Join-Path $bundleRoot 'manifest.json') -Encoding UTF8
Write-Output ('Image snapshot: {0} PNGs, {1} added. Bundle manifest updated.' -f $snapshot.png_files,$copied)
