<#
  Kerosene: publish one release on GitHub (the main copy) and on our Forgejo mirror (git.kerosene.gg), with the same
  notes and the same files. The release scripts (release_<version>.cmd) call it after the tag is pushed to GitHub;
  you can also run it by hand. Safe to run again: it makes what's missing and leaves what's already there, so if one
  side failed, run it again with the same values to finish.

    powershell -NoProfile -ExecutionPolicy Bypass -File tools\publish_release.ps1 `
      -Tag v0.10.2-alpha -Title "Kerosene 0.10.2-alpha" -NotesFile dist\RELEASE-0.10.2.md `
      -Assets "dist\Kerosene-0.10.2-alpha-victory-darner.zip;dist\Kerosene-0.10.2-alpha-larp.zip;dist\Kerosene-0.10.2-alpha-SHA256SUMS.txt"

  The SHA-256 list (release.bat makes it) must be attached too: update.bat only installs a release it can check.

  GitHub: uses the GitHub CLI (gh, logged in). The tag must already be on GitHub (git push origin <tag>).
  Forgejo: the repo there is a pull mirror of GitHub, so this first asks it to sync now (it would otherwise wait for
  its next scheduled sync) and waits until the tag is there, then makes the release and uploads the files. Needs an
  access token with the write:repository scope (Forgejo > Settings > Applications), read from FORGEJO_TOKEN or from
  %APPDATA%\Kerosene\forgejo-token.dat, which this asks for once and keeps encrypted for your Windows account only
  (DPAPI). Delete that file to enter a new token.

  Exit codes: 0 both done; 1 the GitHub release failed (nothing was done on Forgejo); 3 GitHub is done but the
  Forgejo mirror's release isn't (downloads and update.bat work from GitHub; run this again later to finish it).
#>
param(
  [Parameter(Mandatory = $true)][string]$Tag,
  [Parameter(Mandatory = $true)][string]$Title,
  [Parameter(Mandatory = $true)][string]$NotesFile,
  [Parameter(Mandatory = $true)][string]$Assets,          # paths separated by ;
  [string]$Repo = 'ACDevkit/Kerosene',                    # on GitHub
  [string]$Forge = 'https://git.kerosene.gg',
  [string]$ForgeRepo = 'ACDevKit/Kerosene',
  [int]$SyncWaitMinutes = 5,
  [switch]$SkipMirror
)

$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
Add-Type -AssemblyName System.Net.Http
Add-Type -AssemblyName System.Security

function Say([string]$msg) { Write-Host " $msg" }
function Fail([string]$msg) { Write-Host " $msg" -ForegroundColor Red }

# ---- Inputs --------------------------------------------------------------------------------------------------
$Forge = $Forge.TrimEnd('/')
$files = @($Assets.Split(';') | Where-Object { $_.Trim() } | ForEach-Object { (Resolve-Path -LiteralPath $_.Trim()).Path })
if (-not (Test-Path -LiteralPath $NotesFile)) { Fail "Missing the release notes: $NotesFile"; exit 1 }
$NotesFile = (Resolve-Path -LiteralPath $NotesFile).Path
$notes = [string][IO.File]::ReadAllText((Resolve-Path -LiteralPath $NotesFile).ProviderPath, [Text.Encoding]::UTF8)
if (-not $files.Count) { Fail 'No files to attach (-Assets).'; exit 1 }

# Windows PowerShell 5.1 turns a program's error output into a stopping error when it's redirected and
# $ErrorActionPreference is Stop, so every gh call runs through this, and is judged by its exit code.
function Run([scriptblock]$b) { $ErrorActionPreference = 'Continue'; & $b }

# ---- GitHub (the main copy) ----------------------------------------------------------------------------------
function Publish-GitHub {
  Say "GitHub ($Repo):"
  if (-not (Get-Command gh -ErrorAction SilentlyContinue)) { Fail '  The GitHub CLI (gh) is not installed: https://cli.github.com'; return $false }
  Run { & gh auth status *> $null }
  if ($LASTEXITCODE -ne 0) { Fail '  The GitHub CLI isn''t logged in. Run: gh auth login'; return $false }
  Run { & gh api "repos/$Repo/git/ref/tags/$Tag" *> $null }
  if ($LASTEXITCODE -ne 0) { Fail "  The tag $Tag isn't on GitHub. Push it first: git push origin $Tag"; return $false }

  Run { & gh release view $Tag -R $Repo *> $null }
  if ($LASTEXITCODE -ne 0) {
    Run { & gh release create $Tag -R $Repo --verify-tag --latest --title $Title --notes-file $NotesFile @files } | Out-Host
    if ($LASTEXITCODE -ne 0) { Fail '  Making the GitHub release failed (above).'; return $false }
    Say "  Made the release $Tag."
  } else {
    Say "  The release $Tag is already there: adding any missing files."
    $have = @(Run { & gh release view $Tag -R $Repo --json assets -q '.assets[].name' })
    $missing = @($files | Where-Object { $have -notcontains [IO.Path]::GetFileName($_) })
    if ($missing.Count) {
      Run { & gh release upload $Tag -R $Repo @missing } | Out-Host
      if ($LASTEXITCODE -ne 0) { Fail '  Uploading to the GitHub release failed (above).'; return $false }
    }
  }
  # Read it back: every file there, the same size as here.
  $sizes = @{}
  $view = (@(Run { & gh release view $Tag -R $Repo --json assets }) -join "`n") | ConvertFrom-Json
  foreach ($a in @($view.assets)) { $sizes[[string]$a.name] = [long]$a.size }
  foreach ($f in $files) {
    $name = [IO.Path]::GetFileName($f)
    if (-not $sizes.ContainsKey($name) -or $sizes[$name] -ne (Get-Item -LiteralPath $f).Length) { Fail "  $name isn't on the GitHub release at its full size."; return $false }
  }
  Say "  Done: https://github.com/$Repo/releases/tag/$Tag"
  return $true
}

# ---- The Forgejo token ---------------------------------------------------------------------------------------
function Get-ForgejoToken {
  if ($env:FORGEJO_TOKEN) { return $env:FORGEJO_TOKEN }
  $dir = Join-Path $env:APPDATA 'Kerosene'
  $file = Join-Path $dir 'forgejo-token.dat'
  if (Test-Path -LiteralPath $file) {
    $enc = [IO.File]::ReadAllBytes($file)
    $raw = [Security.Cryptography.ProtectedData]::Unprotect($enc, $null, 'CurrentUser')
    return [Text.Encoding]::UTF8.GetString($raw)
  }
  Write-Host ''
  Write-Host " A Forgejo access token is needed once: $Forge/user/settings/applications"
  Write-Host ' (Generate new token, scope write:repository). It is kept encrypted for your Windows account.'
  $sec = Read-Host ' Paste the token' -AsSecureString
  $plain = [Runtime.InteropServices.Marshal]::PtrToStringBSTR([Runtime.InteropServices.Marshal]::SecureStringToBSTR($sec))
  if (-not $plain) { throw 'No token entered.' }
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  $enc = [Security.Cryptography.ProtectedData]::Protect([Text.Encoding]::UTF8.GetBytes($plain), $null, 'CurrentUser')
  [IO.File]::WriteAllBytes($file, $enc)
  return $plain
}

# ---- Forgejo's API -------------------------------------------------------------------------------------------
$api = "$Forge/api/v1/repos/$ForgeRepo"
$http = [System.Net.Http.HttpClient]::new()
$http.Timeout = [TimeSpan]::FromMinutes(30)   # the zips can take a while on a slow upload
$http.DefaultRequestHeaders.UserAgent.ParseAdd('kerosene-release')

function Call([string]$method, [string]$url, $json = $null) {
  $req = [System.Net.Http.HttpRequestMessage]::new([System.Net.Http.HttpMethod]::new($method), $url)
  if ($null -ne $json) {
    $body = $json | ConvertTo-Json -Depth 5
    $req.Content = [System.Net.Http.StringContent]::new($body, [Text.Encoding]::UTF8, 'application/json')
  }
  $res = $http.SendAsync($req).GetAwaiter().GetResult()
  $text = $res.Content.ReadAsStringAsync().GetAwaiter().GetResult()
  [pscustomobject]@{ Code = [int]$res.StatusCode; Body = $(if ($text) { try { $text | ConvertFrom-Json } catch { $text } } else { $null }) }
}

# ---- Forgejo (the mirror) ------------------------------------------------------------------------------------
function Publish-Forgejo {
  Say "Forgejo mirror ($Forge/$ForgeRepo):"
  $token = Get-ForgejoToken
  $http.DefaultRequestHeaders.Remove('Authorization') | Out-Null
  $http.DefaultRequestHeaders.TryAddWithoutValidation('Authorization', "token $token") | Out-Null

  $r = Call GET $api
  if ($r.Code -eq 401 -or $r.Code -eq 403) { Fail '  The token was refused. Delete %APPDATA%\Kerosene\forgejo-token.dat and run this again to enter a new one.'; return $false }
  if ($r.Code -ne 200) { Fail "  Can't reach $Forge/$ForgeRepo (HTTP $($r.Code))."; return $false }

  # The tag reaches the mirror on its next sync: ask for one now, then wait for it.
  $tagUrl = "$api/tags/$([Uri]::EscapeDataString($Tag))"
  if ((Call GET $tagUrl).Code -ne 200) {
    if ($r.Body.mirror) {
      $s = Call POST "$api/mirror-sync"
      if ($s.Code -ge 300) { Say "  Asking the mirror to sync failed (HTTP $($s.Code)); waiting for its own sync instead." } else { Say '  Asked the mirror to sync from GitHub.' }
    }
    Say "  Waiting for $Tag to reach the mirror (up to $SyncWaitMinutes minutes)..."
    $until = (Get-Date).AddMinutes($SyncWaitMinutes)
    while ((Call GET $tagUrl).Code -ne 200) {
      if ((Get-Date) -gt $until) { Fail "  $Tag isn't on the mirror yet. In Forgejo: the repo's Settings > Mirror settings > Synchronize now, then run this again."; return $false }
      Start-Sleep -Seconds 10
    }
  }

  $g = Call GET "$api/releases/tags/$([Uri]::EscapeDataString($Tag))"
  if ($g.Code -eq 200) {
    $rel = $g.Body
    # A release the mirror's sync made for the tag: give it this release's title and notes.
    $p = Call PATCH "$api/releases/$($rel.id)" @{ name = $Title; body = $notes; draft = $false; prerelease = $false }
    if ($p.Code -eq 200) { $rel = $p.Body }
    Say "  The release $Tag is already there: adding any missing files."
  } else {
    # Not a pre-release, so it's the one /releases/latest returns.
    $c = Call POST "$api/releases" @{ tag_name = $Tag; name = $Title; body = $notes; draft = $false; prerelease = $false }
    if ($c.Code -ne 201) { Fail "  Making the release on the mirror failed (HTTP $($c.Code)): $($c.Body | ConvertTo-Json -Compress)"; return $false }
    $rel = $c.Body
    Say "  Made the release $Tag."
  }
  $have = @($rel.assets | ForEach-Object { $_.name })
  foreach ($f in $files) {
    $name = [IO.Path]::GetFileName($f)
    if ($have -contains $name) { Say "  $name is already attached."; continue }
    Say "  Uploading $name ($([math]::Round((Get-Item -LiteralPath $f).Length / 1MB, 1)) MB)..."
    $form = [System.Net.Http.MultipartFormDataContent]::new()
    $stream = [IO.File]::OpenRead($f)
    try {
      $part = [System.Net.Http.StreamContent]::new($stream)
      $type = if ($name -like '*.zip') { 'application/zip' } else { 'text/plain' }
      $part.Headers.ContentType = [System.Net.Http.Headers.MediaTypeHeaderValue]::Parse($type)
      $form.Add($part, 'attachment', $name)
      $res = $http.PostAsync("$api/releases/$($rel.id)/assets?name=$([Uri]::EscapeDataString($name))", $form).GetAwaiter().GetResult()
    } finally { $stream.Dispose() }
    if ([int]$res.StatusCode -ne 201) { Fail "  Uploading $name failed (HTTP $([int]$res.StatusCode))."; return $false }
  }
  # Read it back: every file there, the same size as here.
  $check = Call GET "$api/releases/tags/$([Uri]::EscapeDataString($Tag))"
  foreach ($f in $files) {
    $name = [IO.Path]::GetFileName($f)
    $a = @($check.Body.assets | Where-Object { $_.name -eq $name })[0]
    if (-not $a -or [long]$a.size -ne (Get-Item -LiteralPath $f).Length) { Fail "  $name isn't on the mirror's release at its full size."; return $false }
  }
  Say "  Done: $Forge/$ForgeRepo/releases/tag/$Tag"
  return $true
}

# ---- Both ----------------------------------------------------------------------------------------------------
Write-Host ''
Write-Host " Publishing $Title ($Tag) with $($files.Count) file(s)"
$ok = $false
try { $ok = Publish-GitHub } catch { Fail "  $($_.Exception.Message)" }
if (-not $ok) { Fail 'The GitHub release is not done. Nothing was published on the Forgejo mirror.'; exit 1 }
if ($SkipMirror) { Say 'The Forgejo mirror skipped (-SkipMirror).'; exit 0 }
Write-Host ''
$fj = $false
try { $fj = Publish-Forgejo } catch { Fail "  $($_.Exception.Message)" }
if (-not $fj) { Fail 'GitHub is done (the download links and update.bat work); the Forgejo mirror''s release is not. Run this again later to finish it.'; exit 3 }
exit 0
