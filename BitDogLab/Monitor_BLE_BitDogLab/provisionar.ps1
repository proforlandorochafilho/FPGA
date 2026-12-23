#requires -Version 5.1
[CmdletBinding(DefaultParameterSetName='Cadastrar')]
param(
    [ValidateNotNullOrEmpty()][string]$Porta='COM12',
    [Parameter(ParameterSetName='Cadastrar')][string]$Mac,
    [Parameter(ParameterSetName='Cadastrar')][string]$Arquivo,
    [Parameter(ParameterSetName='Apagar',Mandatory=$true)][switch]$Apagar
)
$ErrorActionPreference='Stop'

# Trabalhe apenas com uma placa de confianca. A porta USB nao autentica
# a placa. O CRC detecta erros de transmissao e nao cifra os dados.
function Wait-BoardLine([IO.Ports.SerialPort]$Serial,[string]$Padrao,[int]$Segundos) {
    $relogio=[Diagnostics.Stopwatch]::StartNew()
    $linha=''
    while ($relogio.Elapsed.TotalSeconds -lt $Segundos) {
        if ($Serial.BytesToRead -eq 0) { Start-Sleep -Milliseconds 20; continue }
        $byte=$Serial.ReadByte()
        if ($byte -eq 10) {
            $linha=$linha.TrimEnd([char]13)
            if ($linha -ceq '[V18] CANCELADO') { throw 'Operacao cancelada na placa.' }
            if ($linha -cmatch '^\[V18\] ERRO(?: |$)') { throw 'A placa informou um erro. Confira o OLED e o estado do cadastro.' }
            if ($linha -cmatch $Padrao) { return $linha }
            if ($linha -cmatch '^\[V18\] ENVIE CHAVE') { throw 'Pedido inesperado. Confira o endereco da pulseira.' }
            $linha=''
        } elseif ($byte -ge 0) {
            $linha+=[char]$byte
            if ($linha.Length -gt 512) { throw 'Linha USB longa demais. Confira o firmware.' }
        }
    }
    throw 'Tempo esgotado. Confira a porta e o OLED. Para configurar, ligue a placa segurando A.'
}

function Send-Registration([IO.Ports.SerialPort]$Serial,[string]$Endereco,[string]$Caminho) {
    # Dados binarios MAC + chave. Nenhuma string contendo a chave.
    $dados=New-Object byte[] 22
    $pacote=New-Object byte[] 45
    $hex=[Text.Encoding]::ASCII.GetBytes('0123456789ABCDEF')
    $fluxo=$null
    try {
        for ($i=0;$i -lt 6;$i++) {
            $dados[$i]=[Convert]::ToByte($Endereco.Substring(2*$i,2),16)
        }
        $fluxo=[IO.File]::Open($Caminho,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
        if ($fluxo.Length -ne 16 -or $fluxo.Read($dados,6,16) -ne 16) {
            throw 'O arquivo privado precisa ter exatamente 16 bytes binarios.'
        }
        # CRC-32/IEEE com inteiros de 64 bits para manter o deslocamento
        # logico no Windows PowerShell 5.1. Enviar primeiro o nibble alto.
        [long]$crc=4294967295
        for ($i=0;$i -lt $dados.Length;$i++) {
            $crc=$crc -bxor [long]$dados[$i]
            for ($bit=0;$bit -lt 8;$bit++) {
                if ($crc -band 1) { $crc=($crc -shr 1) -bxor [long]3988292384 }
                else { $crc=$crc -shr 1 }
            }
        }
        $crc=$crc -bxor [long]4294967295
        [Array]::Copy([Text.Encoding]::ASCII.GetBytes('K18 '),$pacote,4)
        for ($i=0;$i -lt 16;$i++) {
            $pacote[4+2*$i]=$hex[$dados[6+$i] -shr 4]
            $pacote[5+2*$i]=$hex[$dados[6+$i] -band 15]
        }
        for ($i=0;$i -lt 8;$i++) {
            $pacote[36+$i]=$hex[($crc -shr (28-4*$i)) -band 15]
        }
        $pacote[44]=10
        $Serial.Write($pacote,0,$pacote.Length)
    } finally {
        [Array]::Clear($dados,0,$dados.Length)
        [Array]::Clear($pacote,0,$pacote.Length)
        if ($null -ne $fluxo) { $fluxo.Dispose() }
    }
}

if (-not $Apagar) {
    if (-not $Arquivo) { $Arquivo=Join-Path $env:LOCALAPPDATA 'BitDogLab\Xiaomi\auth_key.bin' }
    $privado=Get-Item -LiteralPath $Arquivo -Force
    if ($privado -isnot [IO.FileInfo] -or $privado.Length -ne 16) {
        throw 'O arquivo privado precisa ter exatamente 16 bytes binarios.'
    }
    if ([string]::IsNullOrWhiteSpace($Mac)) { $Mac=Read-Host 'MAC da pulseira (AA:BB:CC:DD:EE:FF)' }
    $Mac=$Mac.Trim()
    if ($Mac -notmatch '^([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}$') { throw 'Use o formato AA:BB:CC:DD:EE:FF.' }
    $endereco=$Mac.Replace(':','').ToUpperInvariant()
    if ($endereco -in @('000000000000','FFFFFFFFFFFF')) { throw 'Endereco invalido.' }
}

$serial=[IO.Ports.SerialPort]::new($Porta,115200)
try {
    $serial.DtrEnable=$true
    $serial.RtsEnable=$true
    $serial.ReadTimeout=500
    $serial.WriteTimeout=3000
    $serial.NewLine=[string][char]10
    $serial.Open()
    $serial.DiscardInBuffer()
    Write-Host 'V1.8. Aguardando a placa em modo de configuracao USB.'
    $estado=Wait-BoardLine $serial '^\[V18\] CONFIG (VAZIO|GRAVADO|INVALIDO)$' 12
    if ($Apagar) {
        if ($estado -ceq '[V18] CONFIG VAZIO') { Write-Host 'A placa ja esta sem cadastro.'; return }
        if ($estado -ceq '[V18] CONFIG INVALIDO') {
            Write-Warning 'O setor 0x1FD000 tem dados desconhecidos ou incompletos. So confirme se pode descartar esses 4096 bytes.'
        }
        $serial.WriteLine('APAGAR18')
        Write-Host 'Confira o OLED e pressione JOY para apagar a credencial da placa. A copia no PC permanece intacta.'
        $null=Wait-BoardLine $serial '^\[V18\] APAGADO$' 45
        Write-Host '[V18] APAGADO'
    } else {
        if ($estado -cne '[V18] CONFIG VAZIO') {
            throw 'Cadastro existente ou invalido. Para substituir, use -Apagar, confirme na placa e depois cadastre novamente.'
        }
        $serial.WriteLine('CAD18 '+$endereco)
        Write-Host ('Confira o final '+$endereco.Substring(8)+' no OLED. Pressione B somente na sua placa para gravar a credencial na Flash.')
        $null=Wait-BoardLine $serial ('^\[V18\] ENVIE CHAVE '+$endereco+'$') 45
        Send-Registration $serial $endereco $privado.FullName
        $null=Wait-BoardLine $serial '^\[V18\] GRAVADO$' 12
        Write-Host '[V18] GRAVADO'
        Write-Host 'Cadastro salvo. Confira a conexao e o monitoramento no OLED.'
    }
} finally {
    $serial.Dispose()
}
