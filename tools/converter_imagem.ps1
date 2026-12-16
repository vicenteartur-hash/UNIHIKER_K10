Add-Type -AssemblyName System.Windows.Forms, System.Drawing

$dialog = New-Object System.Windows.Forms.OpenFileDialog
$dialog.Title = "Selecione a imagem para a TelaK10"
$dialog.Filter = "Imagens (*.png;*.jpg;*.jpeg;*.bmp)|*.png;*.jpg;*.jpeg;*.bmp"

if ($dialog.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) {
    Write-Host "Operacao cancelada." -ForegroundColor Yellow
    exit
}

$arquivoOrigem = $dialog.FileName
$nomeBase = [IO.Path]::GetFileNameWithoutExtension($arquivoOrigem)
$nomeLimpo = ($nomeBase.ToLower() -replace '[^a-z0-9_]', '_') -replace '_+', '_'
$nomeLimpo = $nomeLimpo.Trim('_')
if ([string]::IsNullOrWhiteSpace($nomeLimpo) -or $nomeLimpo[0] -match '[0-9]') {
    $nomeLimpo = "img_" + $nomeLimpo
}

Write-Host "`n=== Conversor de Imagem - TelaK10 ===" -ForegroundColor Cyan
Write-Host "Arquivo: $arquivoOrigem"
Write-Host "`nEscolha o modo de redimensionamento:"
Write-Host "  [1] Logo / Icone (cabe em 120x120 px - padrao)"
Write-Host "  [2] Imagem de Fundo (tela inteira 240x294 px)"
Write-Host "  [3] Tamanho personalizado"
$modo = Read-Host "Opcao (Enter = 1)"

$maxW = 120
$maxH = 120
$preencher = $false

if ($modo -eq "2") {
    $maxW = 240
    $maxH = 294
    $preencher = $true
} elseif ($modo -eq "3") {
    $inW = Read-Host "Largura maxima em pixels (ex: 160)"
    $inH = Read-Host "Altura maxima em pixels (ex: 160)"
    if (-not [int]::TryParse($inW, [ref]$maxW) -or $maxW -le 0) { $maxW = 120 }
    if (-not [int]::TryParse($inH, [ref]$maxH) -or $maxH -le 0) { $maxH = 120 }
}

$nomeVarInput = Read-Host "`nNome do arquivo/variavel (Enter = '$nomeLimpo')"
if (-not [string]::IsNullOrWhiteSpace($nomeVarInput)) {
    $nomeLimpo = ($nomeVarInput.ToLower() -replace '[^a-z0-9_]', '_') -replace '_+', '_'
    $nomeLimpo = $nomeLimpo.Trim('_')
}

$orig = [System.Drawing.Image]::FromFile($arquivoOrigem)

if ($preencher) {
    $destW = $maxW
    $destH = $maxH
} else {
    $ratioX = $maxW / $orig.Width
    $ratioY = $maxH / $orig.Height
    $ratio = [Math]::Min($ratioX, $ratioY)
    if ($ratio -gt 1.0) { $ratio = 1.0 }
    $destW = [Math]::Max(1, [int][Math]::Round($orig.Width * $ratio))
    $destH = [Math]::Max(1, [int][Math]::Round($orig.Height * $ratio))
}

$bmp = New-Object System.Drawing.Bitmap($destW, $destH, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.Clear([System.Drawing.Color]::Black)
$g.DrawImage($orig, 0, 0, $destW, $destH)

$ms = New-Object System.IO.MemoryStream
$bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
$bytes = $ms.ToArray()

$g.Dispose(); $bmp.Dispose(); $orig.Dispose(); $ms.Dispose()

# Detecta automaticamente a pasta src/ do projeto PlatformIO
$raizProjeto = Resolve-Path (Join-Path $PSScriptRoot "..\..\..") -ErrorAction SilentlyContinue
if ($raizProjeto -and (Test-Path (Join-Path $raizProjeto "src"))) {
    $pastaSaida = Join-Path $raizProjeto "src"
} else {
    $pastaSaida = [IO.Path]::GetDirectoryName($arquivoOrigem)
}

$arquivoSaida = Join-Path $pastaSaida "$nomeLimpo.h"
$nomeArray = "${nomeLimpo}_png"

$sb = New-Object System.Text.StringBuilder
[void]$sb.AppendLine("#pragma once")
[void]$sb.AppendLine("#include <Arduino.h>")
[void]$sb.AppendLine("")
[void]$sb.AppendLine("// Gerado por TelaK10 Tools (${destW}x${destH} px | $($bytes.Length) bytes)")
[void]$sb.AppendLine("const uint8_t ${nomeArray}[] PROGMEM = {")

for ($i = 0; $i -lt $bytes.Length; $i += 16) {
    $fim = [Math]::Min($i + 15, $bytes.Length - 1)
    $linhaHex = ($bytes[$i..$fim] | ForEach-Object { "0x{0:X2}" -f $_ }) -join ", "
    if ($fim -lt ($bytes.Length - 1)) {
        [void]$sb.AppendLine("  $linhaHex,")
    } else {
        [void]$sb.AppendLine("  $linhaHex")
    }
}
[void]$sb.AppendLine("};")

[IO.File]::WriteAllText($arquivoSaida, $sb.ToString(), [System.Text.Encoding]::UTF8)

Write-Host "`nConcluido com sucesso!" -ForegroundColor Green
Write-Host "Arquivo salvo em: $arquivoSaida"
Write-Host "Dimensoes finais: ${destW}x${destH} px ($($bytes.Length) bytes)"
Write-Host "`nCole no seu codigo:" -ForegroundColor Yellow
Write-Host "  #include `"$nomeLimpo.h`""
if ($preencher) {
    Write-Host "  tela.imagemFundo($nomeArray, sizeof($nomeArray));"
} else {
    Write-Host "  tela.imagem(1, $nomeArray, sizeof($nomeArray));"
}