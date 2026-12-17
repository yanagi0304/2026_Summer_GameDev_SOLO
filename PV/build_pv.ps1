# LT ライントリガー PV ラフ編集 (約60秒)
# 使い方: powershell -ExecutionPolicy Bypass -File PV\build_pv.ps1
# カットの時刻やテロップは下の「セグメント定義」を書き換えて再実行してください。

$ErrorActionPreference = 'Stop'
$Rec  = 'C:\Users\Owner\Videos\2026-12-18 04-11-51.mp4'   # ゲーム録画
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Work = Join-Path $Root 'work'
$Out  = Join-Path $Root 'LineTrigger_PV_rough.mp4'
$Data     = Join-Path (Split-Path -Parent $Root) 'Project\Data'
$LogoImg  = Join-Path $Data 'Image\Title\TitleLogo.png'
$IntroBgm = Join-Path $Data 'Sound\BGM\BGM_intro_loop.wav'
$BossBgm  = Join-Path $Data 'Sound\BGM\BossBGM.wav'
$BossHit  = 17.55   # BossBGM が盛り上がる秒
$IntroVol = 1.0     # 音量 (1.0 = そのまま)
$BossVol  = 1.0
$GameVol  = 0.0     # 録画のゲーム音 (0 = 消す)
New-Item -ItemType Directory -Force $Work | Out-Null
Copy-Item 'C:\Windows\Fonts\YuGothB.ttc' (Join-Path $Work 'font.ttc') -Force
$Utf8 = New-Object System.Text.UTF8Encoding($false)
$Enc  = @('-r','30','-c:v','libx264','-preset','medium','-crf','18','-pix_fmt','yuv420p','-c:a','aac','-b:a','192k','-ar','48000','-ac','2')

function Get-Sec([string]$ts) { $p = $ts.Split(':'); if ($p.Count -eq 2) { [double]$p[0]*60 + [double]$p[1] } else { [double]$ts } }

# テロップ (帯 + スライドイン文字)
function Get-Telop([string]$text, [double]$st, [double]$et, [double]$y = 0.68, [int]$size = 96) {
  $en = "between(t,$st,$et)"
  $by = [int](1080 * $y - $size * 0.3); $bh = [int]($size * 1.6)
  "drawbox=x=0:y=${by}:w=iw:h=${bh}:color=black@0.45:t=fill:enable='$en'," +
  "drawtext=fontfile=font.ttc:text='$text':fontsize=${size}:fontcolor=white:borderw=7:bordercolor=0x0b4fa8:" +
  "x='(w-tw)/2-max(0,(0.2-(t-$st))*6000)':y=h*${y}:enable='$en'"
}

function Invoke-FF([string]$name, [string[]]$inArgs, [string]$fc, [string[]]$mapArgs) {
  $fcFile = Join-Path $Work "$name.fc.txt"
  [IO.File]::WriteAllText($fcFile, $fc, $Utf8)
  Push-Location $Work
  try {
    & ffmpeg -v error -y @inArgs '-/filter_complex' "$name.fc.txt" @mapArgs @Enc "$name.mp4"
    if ($LASTEXITCODE -ne 0) { throw "ffmpeg failed: $name" }
  } finally { Pop-Location }
  Write-Host "built $name"
}

# 録画からカットを並べたセグメント。shots: @(開始, 長さ, 速度)
function New-Seg([string]$name, $shots, [string]$post = 'null') {
  $in = @(); $fc = ''; $cat = ''; $i = 0
  foreach ($s in $shots) {
    $speed = if ($s.Count -ge 3) { [double]$s[2] } else { 1.0 }
    $in += @('-ss', (Get-Sec $s[0]), '-t', $s[1], '-i', $Rec)
    $k = 1.0 / $speed
    $at = if ($speed -ne 1.0) { ",atempo=$speed" } else { '' }
    $fc += "[${i}:v]setpts=${k}*(PTS-STARTPTS),fps=30,scale=1920:1080,setsar=1[v$i];"
    $fc += "[${i}:a]asetpts=PTS-STARTPTS$at[a$i];"
    $cat += "[v$i][a$i]"; $i++
  }
  $fc += "${cat}concat=n=${i}:v=1:a=1[vc][ac];[vc]${post}[vout]"
  Invoke-FF $name $in $fc @('-map','[vout]','-map','[ac]')
}

# 黒地に文字だけのカード
function New-Card([string]$name, [string]$text, [double]$dur) {
  $in = @('-f','lavfi','-i',"color=c=black:s=1920x1080:r=30:d=$dur",'-f','lavfi','-i','anullsrc=r=48000:cl=stereo')
  $fc = "[0:v]drawtext=fontfile=font.ttc:text='$text':fontsize=110:fontcolor=white:borderw=6:bordercolor=0x0b4fa8:" +
        "x=(w-tw)/2:y=(h-th)/2:alpha='min(1,t*3)'[vout]"
  Invoke-FF $name $in $fc @('-map','[vout]','-map','1:a','-t',$dur)
}

# ロゴ画像 (TitleLogo.png) に白い縁取りを付けた版を一度だけ作る (暗い映像の上でも読めるように)
function New-LogoGlow {
  $fc = "[0:v]format=rgba,scale=1500:-2,pad=iw+60:ih+60:30:30:color=black@0,split[a][b];" +
        "[b]geq=r=255:g=255:b=255:a='alpha(X,Y)',dilation,dilation,dilation,dilation,dilation,dilation,gblur=sigma=2[w];" +
        "[w][a]overlay=0:0:format=auto[out]"
  [IO.File]::WriteAllText((Join-Path $Work 'logo.fc.txt'), $fc, $Utf8)
  Push-Location $Work
  try {
    & ffmpeg -v error -y -i $LogoImg '-/filter_complex' logo.fc.txt -map '[out]' -frames:v 1 logo_glow.png
    if ($LASTEXITCODE -ne 0) { throw 'ffmpeg failed: logo_glow' }
  } finally { Pop-Location }
}

# ゲーム映像 (少しぼかす) の上にロゴを置く。bgStart = 背景に使う録画の時刻
function New-Logo([string]$name, [double]$dur, [string]$bgStart, [string]$extra = '') {
  $in = @('-ss',(Get-Sec $bgStart),'-t',$dur,'-i',$Rec,'-loop','1','-t',$dur,'-i',(Join-Path $Work 'logo_glow.png'),'-f','lavfi','-i','anullsrc=r=48000:cl=stereo')
  $fc = "[0:v]setpts=PTS-STARTPTS,fps=30,scale=1920:1080,setsar=1,boxblur=8:1,eq=brightness=-0.12[bg];" +
        "[1:v]fps=30,format=rgba,fade=t=in:st=0.1:d=0.4:alpha=1[logo];" +
        "[bg][logo]overlay=(W-w)/2:(H-h)/2:shortest=1,fade=t=in:st=0:d=0.4:color=white$extra,format=yuv420p[vout]"
  Invoke-FF $name $in $fc @('-map','[vout]','-map','2:a','-t',$dur)
}

# 4分割画面
function New-Grid([string]$name, $starts, [double]$dur) {
  $in = @(); $fc = ''
  for ($i = 0; $i -lt 4; $i++) {
    $in += @('-ss', (Get-Sec $starts[$i]), '-t', $dur, '-i', $Rec)
    $fc += "[${i}:v]setpts=PTS-STARTPTS,fps=30,scale=944:530,pad=960:540:8:5:color=0x19b5ff[g$i];[${i}:a]asetpts=PTS-STARTPTS[s$i];"
  }
  $fc += "[g0][g1][g2][g3]xstack=inputs=4:layout=0_0|w0_0|0_h0|w0_h0,fade=t=in:st=0:d=0.3:color=white[vout];" +
         "[s0][s1][s2][s3]amix=inputs=4:duration=first[ac]"
  Invoke-FF $name $in $fc @('-map','[vout]','-map','[ac]')
}

# ===== セグメント定義 =====
# 01 掴み: ラセノニウムのセリフ
New-Seg '01_open' @(,@('2:15.85', 1.15, 0.6)) 'fade=t=in:st=0:d=0.3'
# 02 赤い街 (スロー)
New-Seg '02_stage' @(,@('2:20.0', 1.6, 0.5)) ((Get-Telop 'この街で、最後の戦いがはじまる' 0.4 3.2 0.68 84) + ',fade=t=out:st=3.0:d=0.2:color=white')
# 03 タイトル
New-LogoGlow
New-Logo '03_title' 2.6 '2:22.0'
# 04 戦闘
New-Seg '04_combat' @(@('0:42.5',2),@('1:29.0',2),@('1:33.5',2),@('2:52.5',2)) (Get-Telop '剣と弾を、使い分けろ！' 0.3 8)
# 05 移動
New-Seg '05_move' @(@('0:28.0',2),@('1:00.5',2),@('1:48.0',2),@('2:05.0',2)) (Get-Telop 'ビルからビルへ、街を駆けろ！' 0.3 8)
# 06 ウェーブ
New-Seg '06_wave' @(@('0:15.0',2.5),@('0:33.0',1.8),@('0:51.5',1.7)) ((Get-Telop '押し寄せる敵を、殲滅せよ' 2.5 6) + ',fade=t=out:st=5.8:d=0.2:color=white')
# 07 4分割
New-Grid '07_grid' @('0:27.0','1:29.0','2:44.0','1:58.0') 6
# 08 ボス
New-Card '08a_card' 'そして待ち受ける──' 1.5
New-Seg '08b_boss' @(@('2:19.3',2.5),@('2:14.0',1.6),@('2:46.0',2.4)) (Get-Telop '最後の試験──ラセノニウム' 0.3 2.5 0.62 84)
# 09 クライマックス (3:00の爆発は敗北シーンなので2:59台で止める)
New-Seg '09_climax' @(@('2:49.0',1),@('2:51.0',1),@('1:04.5',1),@('2:53.0',1),@('2:55.0',1),@('2:57.5',1),@('2:59.0',1.3)) ((Get-Telop 'その手で、決着をつけろ！' 4.3 7.3) + ',fade=t=out:st=7.0:d=0.3:color=white')
# 10 締め
New-Logo '10_end' 8 '0:18.0' ',fade=t=out:st=7:d=1'

# ===== 映像の連結 =====
$segs = Get-ChildItem $Work -Filter '*.mp4' | Where-Object Name -match '^\d' | Sort-Object Name
[IO.File]::WriteAllLines((Join-Path $Work 'list.txt'), ($segs | ForEach-Object { "file '$($_.Name)'" }), $Utf8)
Push-Location $Work
try { & ffmpeg -v error -y -f concat -safe 0 -i list.txt -c copy _video.mp4 } finally { Pop-Location }

# ===== BGM =====
# 前半は BGM_intro_loop、「そして待ち受ける」カードから BossBGM。
# BossBGM の盛り上がり ($BossHit 秒) がボス登場カットの頭に来るように頭出しする。
$t = 0.0; $cardStart = 0.0; $cardDur = 0.0
foreach ($f in $segs) {
  $d = [double](& ffprobe -v error -show_entries format=duration -of csv=p=0 $f.FullName)
  if ($f.Name -like '08a_*') { $cardStart = $t; $cardDur = $d }
  $t += $d
}
$total = $t
$bossOffset = $BossHit - $cardDur
$ms = [int]($cardStart * 1000)
$fc = "[1:a]aresample=48000,atrim=0:$cardStart,afade=t=out:st=$($cardStart - 0.4):d=0.4,volume=$IntroVol[a1];" +
      "[2:a]aresample=48000,atrim=start=$bossOffset,asetpts=PTS-STARTPTS,adelay=${ms}|${ms},volume=$BossVol[a2];" +
      "[0:a]volume=$GameVol[a0];" +
      "[a1][a2][a0]amix=inputs=3:duration=longest:normalize=0,atrim=0:$total,afade=t=out:st=$($total - 2.5):d=2.5,alimiter=limit=0.95[aout]"
[IO.File]::WriteAllText((Join-Path $Work 'bgm.fc.txt'), $fc, $Utf8)
Push-Location $Work
try {
  & ffmpeg -v error -y -i _video.mp4 -i $IntroBgm -i $BossBgm '-/filter_complex' bgm.fc.txt -map 0:v -map '[aout]' -c:v copy -c:a aac -b:a 192k -movflags +faststart $Out
  if ($LASTEXITCODE -ne 0) { throw 'ffmpeg failed: bgm' }
} finally { Pop-Location }
Write-Host "done: $Out"
