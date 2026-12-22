# SPDX-License-Identifier: GPL-3.0-or-later
# VideoWallScreenSaver - Copyright (c) 2026 Markus Debus
#
# Sets the description and the topics of the GitHub repository fixsomebits/VideoWallScreenSaver.
# The website field is not touched. The topics are replaced, i.e. afterwards the repository has
# exactly the topics listed below.
#
# Requirement: GitHub CLI (gh), signed in with "gh auth login".
# Usage:       powershell -ExecutionPolicy Bypass -File .\Set-RepoInfo.ps1 [-WhatIf]

[CmdletBinding(SupportsShouldProcess = $true)]
param(
    [string]$Repo = 'fixsomebits/VideoWallScreenSaver'
)

$ErrorActionPreference = 'Stop'

$Description = 'Windows screen saver that shows local videos, public webcams and RTSP cameras ' +
               'as a video wall (1 to 16 tiles, several layouts). Uses an installed VLC media player. ' +
               'FixSomeBits project.'

# GitHub topics: lower case, digits and hyphens only, max. 50 characters each, max. 20 topics.
$Topics = @(
    'fixsomebits'
    'screensaver'
    'windows-screensaver'
    'windows'
    'video-wall'
    'webcam'
    'webcams'
    'live-webcam'
    'rtsp'
    'ip-camera'
    'surveillance-camera'
    'hls'
    'vlc'
    'libvlc'
    'cpp'
    'win32'
    'gpl3'
)

# --- checks ------------------------------------------------------------------
if (-not (Get-Command gh -ErrorAction SilentlyContinue)) {
    Write-Host 'GitHub CLI (gh) not found. Install it from https://cli.github.com/ and run "gh auth login".' -ForegroundColor Red
    exit 1
}
& gh auth status *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Host 'GitHub CLI is not signed in. Run "gh auth login" first.' -ForegroundColor Red
    exit 1
}
if ($Topics.Count -gt 20) { throw "Too many topics ($($Topics.Count)), GitHub allows 20." }
foreach ($t in $Topics) {
    if ($t -notmatch '^[a-z0-9][a-z0-9-]{0,49}$') { throw "Invalid topic: '$t'" }
}
if ($Description.Length -gt 350) { throw "Description too long ($($Description.Length) characters, max. 350)." }

& gh repo view $Repo --json name *> $null
if ($LASTEXITCODE -ne 0) {
    Write-Host "Repository $Repo not found (not created yet, or no access)." -ForegroundColor Red
    exit 1
}

# --- description -------------------------------------------------------------
if ($PSCmdlet.ShouldProcess($Repo, 'Set description')) {
    & gh repo edit $Repo --description $Description
    if ($LASTEXITCODE -ne 0) { throw 'Setting the description failed.' }
    Write-Host 'Description set.' -ForegroundColor Green
}

# --- topics (replace all) ----------------------------------------------------
if ($PSCmdlet.ShouldProcess($Repo, "Set topics: $($Topics -join ', ')")) {
    $apiArgs = @('api', '--method', 'PUT', '-H', 'Accept: application/vnd.github+json', "repos/$Repo/topics")
    foreach ($t in $Topics) { $apiArgs += @('-f', "names[]=$t") }
    & gh @apiArgs > $null
    if ($LASTEXITCODE -ne 0) { throw 'Setting the topics failed.' }
    Write-Host "Topics set ($($Topics.Count))." -ForegroundColor Green
}

# --- result ------------------------------------------------------------------
Write-Host ''
$info = (& gh repo view $Repo --json description,repositoryTopics) | Out-String | ConvertFrom-Json
Write-Host "Description: $($info.description)"
Write-Host "Topics:      $((@($info.repositoryTopics) | ForEach-Object { $_.name }) -join ', ')"
