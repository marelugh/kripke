param(
    [string]$OutputDir = 'E:\Kripke\Kripke\rendered_mermaid'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Escape-Xml {
    param([string]$Text)

    if ($null -eq $Text) {
        return ''
    }

    return [System.Security.SecurityElement]::Escape($Text)
}

function Wrap-Text {
    param(
        [string]$Text,
        [int]$MaxChars = 28
    )

    $normalized = ($Text -replace '\s+', ' ').Trim()
    if ([string]::IsNullOrWhiteSpace($normalized)) {
        return @('')
    }

    $words = $normalized -split ' '
    $lines = New-Object System.Collections.Generic.List[string]
    $current = ''

    foreach ($word in $words) {
        if ([string]::IsNullOrEmpty($current)) {
            $current = $word
            continue
        }

        if (($current.Length + 1 + $word.Length) -le $MaxChars) {
            $current += ' ' + $word
        } else {
            $lines.Add($current)
            $current = $word
        }
    }

    if (-not [string]::IsNullOrEmpty($current)) {
        $lines.Add($current)
    }

    return $lines.ToArray()
}

function New-RectNode {
    param(
        [string]$Id,
        [double]$X,
        [double]$Y,
        [string]$Text,
        [double]$Width = 460,
        [double]$MinHeight = 84,
        [string]$Fill = '#fffefb',
        [string]$Stroke = '#5b6865',
        [int]$MaxChars = 28
    )

    return [pscustomobject]@{
        Id = $Id
        Shape = 'rect'
        X = $X
        Y = $Y
        Width = $Width
        MinHeight = $MinHeight
        Fill = $Fill
        Stroke = $Stroke
        MaxChars = $MaxChars
        Text = $Text
        Lines = @()
        Height = 0.0
    }
}

function New-DiamondNode {
    param(
        [string]$Id,
        [double]$X,
        [double]$Y,
        [string]$Text,
        [double]$Width = 330,
        [double]$MinHeight = 138,
        [string]$Fill = '#eef5f2',
        [string]$Stroke = '#5b6865',
        [int]$MaxChars = 22
    )

    return [pscustomobject]@{
        Id = $Id
        Shape = 'diamond'
        X = $X
        Y = $Y
        Width = $Width
        MinHeight = $MinHeight
        Fill = $Fill
        Stroke = $Stroke
        MaxChars = $MaxChars
        Text = $Text
        Lines = @()
        Height = 0.0
    }
}

function Measure-Nodes {
    param([object[]]$Nodes)

    foreach ($node in $Nodes) {
        $lines = @(Wrap-Text -Text $node.Text -MaxChars $node.MaxChars)
        $lineCount = [Math]::Max(1, $lines.Count)
        $lineHeight = if ($node.Shape -eq 'diamond') { 20 } else { 22 }
        $padding = if ($node.Shape -eq 'diamond') { 64 } else { 36 }
        $node.Lines = $lines
        $node.Height = [Math]::Max($node.MinHeight, ($lineCount * $lineHeight) + $padding)
    }
}

function Get-Anchor {
    param(
        [object]$Node,
        [double]$TargetX,
        [double]$TargetY
    )

    $dx = $TargetX - $Node.X
    $dy = $TargetY - $Node.Y

    if ([Math]::Abs($dx) -lt 0.001 -and [Math]::Abs($dy) -lt 0.001) {
        return @{ X = $Node.X; Y = $Node.Y }
    }

    $halfWidth = $Node.Width / 2.0
    $halfHeight = $Node.Height / 2.0

    if ($Node.Shape -eq 'diamond') {
        $factor = 1.0 / (([Math]::Abs($dx) / $halfWidth) + ([Math]::Abs($dy) / $halfHeight))
    } else {
        $factor = 1.0 / [Math]::Max(([Math]::Abs($dx) / $halfWidth), ([Math]::Abs($dy) / $halfHeight))
    }

    return @{
        X = $Node.X + ($dx * $factor)
        Y = $Node.Y + ($dy * $factor)
    }
}

function Add-Arrow {
    param(
        [System.Collections.Generic.List[string]]$Parts,
        [object]$FromNode,
        [object]$ToNode,
        [string]$Label = ''
    )

    $startPoint = Get-Anchor -Node $FromNode -TargetX $ToNode.X -TargetY $ToNode.Y
    $endPoint = Get-Anchor -Node $ToNode -TargetX $FromNode.X -TargetY $FromNode.Y

    $Parts.Add("<line x1=""$([Math]::Round($startPoint.X,2))"" y1=""$([Math]::Round($startPoint.Y,2))"" x2=""$([Math]::Round($endPoint.X,2))"" y2=""$([Math]::Round($endPoint.Y,2))"" stroke=""#6f827e"" stroke-width=""2.4"" />")

    $angle = [Math]::Atan2(($endPoint.Y - $startPoint.Y), ($endPoint.X - $startPoint.X))
    $arrowSize = 11.5
    $spread = [Math]::PI / 7.0
    $x3 = $endPoint.X - [Math]::Cos($angle - $spread) * $arrowSize
    $y3 = $endPoint.Y - [Math]::Sin($angle - $spread) * $arrowSize
    $x4 = $endPoint.X - [Math]::Cos($angle + $spread) * $arrowSize
    $y4 = $endPoint.Y - [Math]::Sin($angle + $spread) * $arrowSize
    $Parts.Add("<polygon points=""$([Math]::Round($endPoint.X,2)),$([Math]::Round($endPoint.Y,2)) $([Math]::Round($x3,2)),$([Math]::Round($y3,2)) $([Math]::Round($x4,2)),$([Math]::Round($y4,2))"" fill=""#6f827e"" />")

    if (-not [string]::IsNullOrWhiteSpace($Label)) {
        $midX = ($startPoint.X + $endPoint.X) / 2.0
        $midY = ($startPoint.Y + $endPoint.Y) / 2.0 - 8.0
        $Parts.Add("<text x=""$([Math]::Round($midX,2))"" y=""$([Math]::Round($midY,2))"" text-anchor=""middle"" font-family=""Segoe UI, Noto Sans, Arial"" font-size=""14"" fill=""#445754"">$(Escape-Xml $Label)</text>")
    }
}

function Add-Node {
    param(
        [System.Collections.Generic.List[string]]$Parts,
        [object]$Node
    )

    $x = $Node.X - ($Node.Width / 2.0)
    $y = $Node.Y - ($Node.Height / 2.0)

    if ($Node.Shape -eq 'diamond') {
        $top = "$([Math]::Round($Node.X,2)),$([Math]::Round($Node.Y - ($Node.Height / 2.0),2))"
        $right = "$([Math]::Round($Node.X + ($Node.Width / 2.0),2)),$([Math]::Round($Node.Y,2))"
        $bottom = "$([Math]::Round($Node.X,2)),$([Math]::Round($Node.Y + ($Node.Height / 2.0),2))"
        $left = "$([Math]::Round($Node.X - ($Node.Width / 2.0),2)),$([Math]::Round($Node.Y,2))"
        $Parts.Add("<polygon points=""$top $right $bottom $left"" fill=""$($Node.Fill)"" stroke=""$($Node.Stroke)"" stroke-width=""2.2"" />")
    } else {
        $Parts.Add("<rect x=""$([Math]::Round($x,2))"" y=""$([Math]::Round($y,2))"" width=""$([Math]::Round($Node.Width,2))"" height=""$([Math]::Round($Node.Height,2))"" rx=""18"" ry=""18"" fill=""$($Node.Fill)"" stroke=""$($Node.Stroke)"" stroke-width=""2.2"" />")
    }

    $lineHeight = if ($Node.Shape -eq 'diamond') { 20.0 } else { 22.0 }
    $startY = $Node.Y - ((($Node.Lines.Count - 1) * $lineHeight) / 2.0)

    for ($i = 0; $i -lt $Node.Lines.Count; $i++) {
        $textY = $startY + ($i * $lineHeight)
        $Parts.Add("<text x=""$([Math]::Round($Node.X,2))"" y=""$([Math]::Round($textY,2))"" text-anchor=""middle"" dominant-baseline=""middle"" font-family=""Segoe UI, Noto Sans, Arial"" font-size=""16"" fill=""#2f3e3d"">$(Escape-Xml $Node.Lines[$i])</text>")
    }
}

function Render-Diagram {
    param(
        [int]$Width,
        [int]$Height,
        [object[]]$Nodes,
        [object[]]$Edges,
        [string]$OutputPath
    )

    Measure-Nodes -Nodes $Nodes

    $nodeMap = @{}
    foreach ($node in $Nodes) {
        $nodeMap[$node.Id] = $node
    }

    $parts = New-Object System.Collections.Generic.List[string]
    $parts.Add('<?xml version="1.0" encoding="UTF-8"?>')
    $parts.Add("<svg xmlns=""http://www.w3.org/2000/svg"" width=""$Width"" height=""$Height"" viewBox=""0 0 $Width $Height"">")
    $parts.Add('<rect width="100%" height="100%" fill="#fbfdfc" />')

    foreach ($edge in $Edges) {
        Add-Arrow -Parts $parts -FromNode $nodeMap[$edge.From] -ToNode $nodeMap[$edge.To] -Label $edge.Label
    }

    foreach ($node in $Nodes) {
        Add-Node -Parts $parts -Node $node
    }

    $parts.Add('</svg>')
    Set-Content -Path $OutputPath -Value ($parts -join [Environment]::NewLine) -Encoding UTF8
}

function New-Edge {
    param(
        [string]$From,
        [string]$To,
        [string]$Label = ''
    )

    return [pscustomobject]@{
        From = $From
        To = $To
        Label = $Label
    }
}

if (-not (Test-Path -LiteralPath $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir | Out-Null
}

$warnFill = '#fdeaea'
$warnStroke = '#b96262'
$cancelFill = '#fff6d8'
$cancelStroke = '#b59743'
$successFill = '#e8f5ea'
$successStroke = '#5b8f67'

$nodes1 = @(
    (New-RectNode -Id 'a' -X 840 -Y 100 -Text 'Выбор файла .smv'),
    (New-DiamondNode -Id 'b' -X 840 -Y 250 -Text 'Файл выбран?'),
    (New-RectNode -Id 'c' -X 260 -Y 250 -Text 'Завершить импорт без изменений' -Width 360 -Fill $cancelFill -Stroke $cancelStroke -MaxChars 24),
    (New-RectNode -Id 'd' -X 840 -Y 400 -Text 'Чтение текста файла'),
    (New-RectNode -Id 'e' -X 840 -Y 550 -Text 'Разбор MODULE main, состояний, переходов, предикатов и формул' -Width 540 -MaxChars 28),
    (New-DiamondNode -Id 'f' -X 840 -Y 710 -Text 'Разбор выполнен успешно?'),
    (New-RectNode -Id 'g' -X 1420 -Y 710 -Text 'Показать сообщение об ошибке' -Width 340 -Fill $warnFill -Stroke $warnStroke -MaxChars 22),
    (New-DiamondNode -Id 'h' -X 840 -Y 870 -Text 'Текущая модель уже содержит данные?'),
    (New-RectNode -Id 'i' -X 840 -Y 1020 -Text 'Запросить подтверждение замены' -Width 380 -MaxChars 22),
    (New-DiamondNode -Id 'j' -X 840 -Y 1170 -Text 'Замена подтверждена?'),
    (New-RectNode -Id 'k' -X 260 -Y 1170 -Text 'Завершить без замены модели' -Width 340 -Fill $cancelFill -Stroke $cancelStroke -MaxChars 22),
    (New-RectNode -Id 'l' -X 840 -Y 1330 -Text 'Сформировать Snapshot и восстановить модель' -Width 460 -MaxChars 24),
    (New-RectNode -Id 'm' -X 840 -Y 1490 -Text 'Обновить сцену, предикаты и список формул' -Width 460 -MaxChars 24),
    (New-RectNode -Id 'n' -X 840 -Y 1650 -Text 'Показать сообщение об успешном импорте' -Width 420 -Fill $successFill -Stroke $successStroke -MaxChars 24)
)

$edges1 = @(
    (New-Edge -From 'a' -To 'b'),
    (New-Edge -From 'b' -To 'c' -Label 'нет'),
    (New-Edge -From 'b' -To 'd' -Label 'да'),
    (New-Edge -From 'd' -To 'e'),
    (New-Edge -From 'e' -To 'f'),
    (New-Edge -From 'f' -To 'g' -Label 'нет'),
    (New-Edge -From 'f' -To 'h' -Label 'да'),
    (New-Edge -From 'h' -To 'i' -Label 'да'),
    (New-Edge -From 'h' -To 'l' -Label 'нет'),
    (New-Edge -From 'i' -To 'j'),
    (New-Edge -From 'j' -To 'k' -Label 'нет'),
    (New-Edge -From 'j' -To 'l' -Label 'да'),
    (New-Edge -From 'l' -To 'm'),
    (New-Edge -From 'm' -To 'n')
)

$nodes2 = @(
    (New-RectNode -Id 'a' -X 840 -Y 100 -Text 'Проверить, что модель содержит состояния' -Width 420 -MaxChars 24),
    (New-DiamondNode -Id 'b' -X 840 -Y 250 -Text 'Модель пуста?'),
    (New-RectNode -Id 'c' -X 1420 -Y 250 -Text 'Показать предупреждение' -Width 320 -Fill $warnFill -Stroke $warnStroke -MaxChars 20),
    (New-RectNode -Id 'd' -X 840 -Y 400 -Text 'Сформировать MODULE, VAR и init(state)' -Width 440 -MaxChars 24),
    (New-RectNode -Id 'e' -X 840 -Y 560 -Text 'Построить next(state) по переходам модели' -Width 440 -MaxChars 24),
    (New-RectNode -Id 'f' -X 840 -Y 720 -Text 'Добавить self-loop для тупиковых состояний' -Width 440 -MaxChars 24),
    (New-RectNode -Id 'g' -X 840 -Y 880 -Text 'Сформировать DEFINE, CTLSPEC и LTLSPEC' -Width 440 -MaxChars 24),
    (New-RectNode -Id 'h' -X 840 -Y 1040 -Text 'Выбор имени выходного файла' -Width 380 -MaxChars 22),
    (New-DiamondNode -Id 'i' -X 840 -Y 1190 -Text 'Путь сохранения выбран?'),
    (New-RectNode -Id 'j' -X 260 -Y 1190 -Text 'Завершить экспорт без записи' -Width 340 -Fill $cancelFill -Stroke $cancelStroke -MaxChars 22),
    (New-DiamondNode -Id 'k' -X 840 -Y 1340 -Text 'Файл открыт на запись?'),
    (New-RectNode -Id 'l' -X 1420 -Y 1340 -Text 'Показать предупреждение о записи' -Width 360 -Fill $warnFill -Stroke $warnStroke -MaxChars 22),
    (New-RectNode -Id 'm' -X 840 -Y 1500 -Text 'Записать текст nuXmv в файл' -Width 360 -MaxChars 22),
    (New-RectNode -Id 'n' -X 840 -Y 1660 -Text 'Показать сообщение об успешном экспорте' -Width 420 -Fill $successFill -Stroke $successStroke -MaxChars 24)
)

$edges2 = @(
    (New-Edge -From 'a' -To 'b'),
    (New-Edge -From 'b' -To 'c' -Label 'да'),
    (New-Edge -From 'b' -To 'd' -Label 'нет'),
    (New-Edge -From 'd' -To 'e'),
    (New-Edge -From 'e' -To 'f'),
    (New-Edge -From 'f' -To 'g'),
    (New-Edge -From 'g' -To 'h'),
    (New-Edge -From 'h' -To 'i'),
    (New-Edge -From 'i' -To 'j' -Label 'нет'),
    (New-Edge -From 'i' -To 'k' -Label 'да'),
    (New-Edge -From 'k' -To 'l' -Label 'нет'),
    (New-Edge -From 'k' -To 'm' -Label 'да'),
    (New-Edge -From 'm' -To 'n')
)

$nodes3 = @(
    (New-RectNode -Id 'a' -X 840 -Y 100 -Text 'Получить и нормализовать текст формулы' -Width 420 -MaxChars 24),
    (New-DiamondNode -Id 'b' -X 840 -Y 250 -Text 'Текст пуст?'),
    (New-RectNode -Id 'c' -X 260 -Y 250 -Text 'Показать подсказку и запретить OK' -Width 360 -Fill $cancelFill -Stroke $cancelStroke -MaxChars 22),
    (New-RectNode -Id 'd' -X 840 -Y 400 -Text 'Выполнить токенизацию строки' -Width 360 -MaxChars 22),
    (New-DiamondNode -Id 'e' -X 840 -Y 550 -Text 'Токенизация прошла успешно?'),
    (New-RectNode -Id 'f' -X 1420 -Y 550 -Text 'Показать сообщение об ошибке' -Width 340 -Fill $warnFill -Stroke $warnStroke -MaxChars 22),
    (New-RectNode -Id 'g' -X 840 -Y 710 -Text 'Проверить допустимость токенов и операторов выбранного режима' -Width 560 -MaxChars 30),
    (New-RectNode -Id 'h' -X 840 -Y 880 -Text 'Выполнить проход автомата Operand/Operator' -Width 460 -MaxChars 24),
    (New-DiamondNode -Id 'i' -X 840 -Y 1040 -Text 'Скобки и завершенность формулы корректны?'),
    (New-RectNode -Id 'j' -X 1420 -Y 1040 -Text 'Показать ошибку и запретить OK' -Width 340 -Fill $warnFill -Stroke $warnStroke -MaxChars 22),
    (New-RectNode -Id 'k' -X 840 -Y 1200 -Text 'Подтвердить корректность и разрешить OK' -Width 420 -Fill $successFill -Stroke $successStroke -MaxChars 24)
)

$edges3 = @(
    (New-Edge -From 'a' -To 'b'),
    (New-Edge -From 'b' -To 'c' -Label 'да'),
    (New-Edge -From 'b' -To 'd' -Label 'нет'),
    (New-Edge -From 'd' -To 'e'),
    (New-Edge -From 'e' -To 'f' -Label 'нет'),
    (New-Edge -From 'e' -To 'g' -Label 'да'),
    (New-Edge -From 'g' -To 'h'),
    (New-Edge -From 'h' -To 'i'),
    (New-Edge -From 'i' -To 'j' -Label 'нет'),
    (New-Edge -From 'i' -To 'k' -Label 'да')
)

$out1 = Join-Path $OutputDir 'figure_01.svg'
$out2 = Join-Path $OutputDir 'figure_02.svg'
$out3 = Join-Path $OutputDir 'figure_03.svg'

Render-Diagram -Width 1680 -Height 1760 -Nodes $nodes1 -Edges $edges1 -OutputPath $out1
Render-Diagram -Width 1680 -Height 1780 -Nodes $nodes2 -Edges $edges2 -OutputPath $out2
Render-Diagram -Width 1680 -Height 1300 -Nodes $nodes3 -Edges $edges3 -OutputPath $out3

$manifest = @($out1, $out2, $out3)
$nl = [Environment]::NewLine
$manifestPath = Join-Path -Path $OutputDir -ChildPath "manifest.txt"
Set-Content -Path $manifestPath -Value ([string]::Join($nl, $manifest)) -Encoding UTF8

$manifest

