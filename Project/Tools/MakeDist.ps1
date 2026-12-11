# 配布用フォルダを作る (Project/Dist/Game)
#   1. Releaseビルド  2. exeとDataをコピー  3. モデル・画像・シェーダー・BGMを鍵付きの.dxaに固める
#   4. 固めた元のフォルダを消す (元のProject/Dataには触らない)
#
# 準備: DxLib公式の配布物にある DxaEncode.exe を、このファイルと同じToolsフォルダに置く
# 実行: pwsh -ExecutionPolicy Bypass -File Tools\MakeDist.ps1
param([string]$Encoder = (Join-Path $PSScriptRoot 'DxaEncode.exe'))
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$dist = Join-Path $root 'Dist\Game'

if (-not (Test-Path -LiteralPath $Encoder)) { throw "DxaEncode.exeがありません。ここに置いてください: $Encoder" }
$Encoder = (Resolve-Path -LiteralPath $Encoder).Path

# 鍵 (無ければ作る。gitには入らない)
$keyFile = Join-Path $root 'Src\Application\ArchiveKey.h'
if (-not (Test-Path -LiteralPath $keyFile)) {
    $rng = [Security.Cryptography.RandomNumberGenerator]::Create()
    $bytes = New-Object byte[] 16
    $rng.GetBytes($bytes)
    $newKey = -join ($bytes | ForEach-Object { $_.ToString('x2') })
    [IO.File]::WriteAllText($keyFile, "#pragma once`r`n#define ARCHIVE_KEY `"$newKey`"`r`n")
    # 新しい鍵で確実にコンパイルし直す
    (Get-Item -LiteralPath (Join-Path $root 'Src\Application\Application.cpp')).LastWriteTime = Get-Date
}
$match = [regex]::Match([IO.File]::ReadAllText($keyFile), 'ARCHIVE_KEY\s+"([^"]+)"')
if (-not $match.Success) { throw "鍵を読み取れません: $keyFile" }
$key = $match.Groups[1].Value

# Releaseビルド
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$msbuild = & $vswhere -latest -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
& $msbuild (Join-Path $root 'Project.sln') /p:Configuration=Release /p:Platform=x64 /m /v:m /nologo
if ($LASTEXITCODE -ne 0) { throw 'Releaseビルドに失敗しました' }

# 作り直す
if (Test-Path -LiteralPath $dist) { Remove-Item -LiteralPath $dist -Recurse -Force }
New-Item -ItemType Directory -Force $dist | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'x64\Release\Project.exe') $dist

# 配らないものを除いてコピー (Edit用のブック、元データ、ログ、没フォルダ)
$data = Join-Path $dist 'Data'
robocopy (Join-Path $root 'Data') $data /E /XF *.xlsm *.fbx *.txt *.blend '~$*' /XD '没' /NFL /NDL /NJH /NJS | Out-Null
if ($LASTEXITCODE -ge 8) { throw 'Dataのコピーに失敗しました' }

# 固める
foreach ($name in 'Model', 'Image', 'Shader', 'Sound\BGM') {
    $folder = Join-Path $data $name
    if (-not (Test-Path -LiteralPath $folder)) { throw "フォルダがありません: $folder" }
    $leaf = Split-Path $folder -Leaf
    $archive = "$folder.dxa"

    Push-Location (Split-Path $folder)
    try { & $Encoder "-K:$key" $leaf | Out-Null } finally { Pop-Location }

    # 固まっていなければ、元のフォルダを消さずに止める
    if (-not (Test-Path -LiteralPath $archive) -or (Get-Item -LiteralPath $archive).Length -eq 0) {
        throw "固められませんでした: $name (DxaEncodeの使い方が違うかもしれません)"
    }
    Remove-Item -LiteralPath $folder -Recurse -Force
}

# 素材がそのまま残っていないか確認
$left = Get-ChildItem $data -Recurse -File -Include *.mv1, *.png, *.jpg, *.jpeg, *.exr, *.wav, *.cso
if ($left) { throw "素材が残っています:`n$($left.FullName -join "`n")" }

Write-Host "`n完成: $dist"
Write-Host '渡す前に、このフォルダのProject.exeを起動して、モデルや音が出るか確認してください。'