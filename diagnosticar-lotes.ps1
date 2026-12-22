param(
    [string]$PastaDados = (Join-Path $env:LOCALAPPDATA 'MoneyParcelas\Dados')
)

# Read-only support summary. Never emit account, payee, Memo, amounts, dates
# of installments or the financial file path. Never repair/delete a journal.
$ErrorActionPreference = 'Stop'
$items = @()
$exists = Test-Path -LiteralPath $PastaDados -PathType Container
if ($exists) {
    foreach ($file in Get-ChildItem -LiteralPath $PastaDados -File -Filter 'lote-*.ini') {
        if ($file.Name -notmatch '^lote-[0-9a-f]{16}\.ini$') { continue }
        $item = [ordered]@{
            registro = $file.Name
            atualizado_utc = $file.LastWriteTimeUtc.ToString('o')
            leitura = 'indisponivel'
            versao_diario = $null
            fase = $null
            confirmadas_no_diario = $null
            total_parcelas = $null
            sha256_diario = $null
        }
        try {
            if ($file.Length -gt 131072) { throw 'oversized' }
            $raw = [IO.File]::ReadAllText($file.FullName)
            $fields = @{}
            foreach ($match in [regex]::Matches($raw, '(?m)^\s*(version|phase|confirmed|count)\s*=\s*([^\r\n]*)')) {
                $fields[$match.Groups[1].Value.ToLowerInvariant()] = $match.Groups[2].Value.Trim()
            }
            $version = 0; $confirmed = 0; $count = 0
            $valid = [int]::TryParse($fields['version'], [ref]$version) -and $version -ge 1 -and $version -le 4
            $valid = $valid -and [int]::TryParse($fields['confirmed'], [ref]$confirmed) -and $confirmed -ge 0
            $valid = $valid -and [int]::TryParse($fields['count'], [ref]$count) -and $count -ge 2 -and $count -le 600 -and $confirmed -le $count
            $valid = $valid -and $fields['phase'] -in @('prepared','attempt','confirmed','done')
            if ($valid) {
                $item.versao_diario = $version
                $item.fase = $fields['phase']
                $item.confirmadas_no_diario = $confirmed
                $item.total_parcelas = $count
                $item.leitura = 'resumo_lido'
            } else { $item.leitura = 'campos_invalidos' }
            $item.sha256_diario = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
        } catch { $item.leitura = 'indisponivel' }
        $items += [pscustomobject]$item
    }
}
[ordered]@{
    formato = 'money100-resumo-lotes-v1'
    aviso = 'Leitura do diario; nao confirma quais parcelas existem no Money. Nenhum arquivo foi alterado.'
    pasta_encontrada = $exists
    quantidade = $items.Count
    registros = $items
} | ConvertTo-Json -Depth 4
