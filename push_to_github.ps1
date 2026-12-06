# ==============================================================================
# PowerShell Script: Push Proyek Aether AI VST3 Sub-Host ke GitHub
# ==============================================================================
# Cara pakai:
# 1. Ekstrak file ZIP ke dalam folder proyekmu
# 2. Klik kanan di dalam folder -> Open in Terminal / PowerShell
# 3. Jalankan: .\push_to_github.ps1
# ==============================================================================

$ErrorActionPreference = "Stop"

Write-Host "=== Aether AI VST3 Sub-Host - GitHub Auto Push ===" -ForegroundColor Cyan

$repoUrl = Read-Host "Masukkan URL Repository GitHub kamu (contoh: https://github.com/username/aether-ai-vst3.git)"

if ([string]::IsNullOrWhiteSpace($repoUrl)) {
    Write-Host "URL Repository tidak boleh kosong!" -ForegroundColor Red
    exit 1
}

if (-not (Test-Path ".git")) {
    Write-Host "[1/5] Inisialisasi Git repository..." -ForegroundColor Yellow
    git init
}

Write-Host "[2/5] Menambahkan semua file proyek & workflow GitHub Actions..." -ForegroundColor Yellow
git add .

$timestamp = Get-Date -Format "yyyy-MM-dd HH:mm"
git commit -m "Build: Aether AI Universal VST3 Sub-Host ($timestamp)"

Write-Host "[3/5] Mengatur branch utama ke 'main'..." -ForegroundColor Yellow
git branch -M main

Write-Host "[4/5] Menghubungkan remote origin..." -ForegroundColor Yellow
$existingRemote = git remote
if ($existingRemote -contains "origin") {
    git remote set-url origin $repoUrl
} else {
    git remote add origin $repoUrl
}

Write-Host "[5/5] Mengunggah kode ke GitHub..." -ForegroundColor Yellow
git push -u origin main --force

Write-Host ""
Write-Host "SELESAI! Silakan buka tab 'Actions' di repository GitHub kamu untuk mengunduh file .vst3 hasil compile!" -ForegroundColor Green
