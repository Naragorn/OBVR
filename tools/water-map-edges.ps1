# Reads reflection maps written by the water-map-edges scenarios
# (OBVR-WaterMap-map.png, tools/hand-scripts/water-map-edges-*.txt) and says
# what their hard edges look like: a texel is on an edge when its two
# neighbours across it (left and right, or above and below) differ by at
# least -Threshold grey units (the three channels added, 765 at most), and it
# lies between when its own value is at least a quarter of that difference
# away from both of them. One sample a texel puts every texel on one side of
# an edge, so a map rendered so has none between except where a texture's own
# gradient is that steep; several samples a texel leave the edge's texels
# between - the staircase that crawls under a turning head is gone.
#
#   powershell -ExecutionPolicy Bypass -File tools\water-map-edges.ps1 -Maps a.png,b.png,c.png [-Out folder]
#
# With -Out the same cut of every map (the window of the first map with the
# most edge texels, a sixteenth of the side; -Window x,y in fractions of the
# side picks another) is written there enlarged to 512 pixels without
# smoothing, as cut-<n>-<map's folder>.png, for looking at the texels.

[CmdletBinding()]
param(
	[Parameter(Mandatory = $true)][string[]]$Maps,
	[string]$Out = "",
	[int]$Threshold = 150,
	[string]$Window = ""
)

$ErrorActionPreference = "Stop"

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class WaterMapEdges {
	public static int[] Gray(string path, out int width, out int height) {
		using (Bitmap bmp = new Bitmap(path)) {
			width = bmp.Width; height = bmp.Height;
			BitmapData data = bmp.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.ReadOnly, PixelFormat.Format24bppRgb);
			byte[] bytes = new byte[data.Stride * height];
			Marshal.Copy(data.Scan0, bytes, 0, bytes.Length);
			bmp.UnlockBits(data);
			int[] gray = new int[width * height];
			for (int y = 0; y < height; y++) {
				int o = y * data.Stride;
				for (int x = 0; x < width; x++) {
					int i = o + x * 3;
					gray[y * width + x] = bytes[i] + bytes[i + 1] + bytes[i + 2];
				}
			}
			return gray;
		}
	}

	// 0 = no edge here, 1 = on an edge and on one of its sides, 2 = on an edge and between.
	// Of the two directions the one with the bigger difference decides.
	public static byte[] Classify(int[] g, int width, int height, int threshold) {
		byte[] kind = new byte[width * height];
		for (int y = 1; y < height - 1; y++) {
			for (int x = 1; x < width - 1; x++) {
				int i = y * width + x;
				int a = g[i - 1], b = g[i + 1], c = g[i - width], d = g[i + width];
				int across = Math.Abs(a - b), down = Math.Abs(c - d);
				int lo, hi, diff;
				if (across >= down) { lo = Math.Min(a, b); hi = Math.Max(a, b); diff = across; }
				else { lo = Math.Min(c, d); hi = Math.Max(c, d); diff = down; }
				if (diff < threshold) continue;
				int quarter = diff / 4;
				kind[i] = (byte)(g[i] >= lo + quarter && g[i] <= hi - quarter ? 2 : 1);
			}
		}
		return kind;
	}

	public static void Count(byte[] kind, out int edge, out int between) {
		edge = 0; between = 0;
		for (int i = 0; i < kind.Length; i++) {
			if (kind[i] != 0) edge++;
			if (kind[i] == 2) between++;
		}
	}

	// The window (side `size`, stepped by half of it) with the most edge texels.
	public static void BestWindow(byte[] kind, int width, int height, int size, out int bestX, out int bestY) {
		int best = -1; bestX = 0; bestY = 0;
		for (int y = 0; y + size <= height; y += size / 2) {
			for (int x = 0; x + size <= width; x += size / 2) {
				int n = 0;
				for (int v = y; v < y + size; v++) {
					int o = v * width;
					for (int u = x; u < x + size; u++) if (kind[o + u] != 0) n++;
				}
				if (n > best) { best = n; bestX = x; bestY = y; }
			}
		}
	}

	public static void Cut(string path, int x, int y, int size, int outSize, string outPath) {
		using (Bitmap bmp = new Bitmap(path))
		using (Bitmap cut = new Bitmap(outSize, outSize, PixelFormat.Format24bppRgb))
		using (Graphics gfx = Graphics.FromImage(cut)) {
			gfx.InterpolationMode = InterpolationMode.NearestNeighbor;
			gfx.PixelOffsetMode = PixelOffsetMode.Half;
			gfx.DrawImage(bmp, new Rectangle(0, 0, outSize, outSize), new Rectangle(x, y, size, size), GraphicsUnit.Pixel);
			cut.Save(outPath, ImageFormat.Png);
		}
	}
}
"@

# powershell -File hands a,b,c over as one string, so the commas are split here too.
$paths = @($Maps | ForEach-Object { $_.Split(",") } | Where-Object { $_ -ne "" } | ForEach-Object { (Resolve-Path -LiteralPath $_).Path })
$fx = -1.0; $fy = -1.0
if ($Window -ne "") {
	$w = $Window.Split(",")
	if ($w.Count -ne 2) { throw "-Window takes x,y in fractions of the map's side" }
	$fx = [double]::Parse($w[0], [cultureinfo]::InvariantCulture); $fy = [double]::Parse($w[1], [cultureinfo]::InvariantCulture)
}
if ($Out -ne "") { New-Item -ItemType Directory -Force -Path $Out | Out-Null; $Out = (Resolve-Path -LiteralPath $Out).Path }

$lines = @()
$n = 0
foreach ($p in $paths) {
	$n++
	$width = 0; $height = 0
	$gray = [WaterMapEdges]::Gray($p, [ref]$width, [ref]$height)
	$kind = [WaterMapEdges]::Classify($gray, $width, $height, $Threshold)
	$edge = 0; $between = 0
	[WaterMapEdges]::Count($kind, [ref]$edge, [ref]$between)
	$size = [int]($width / 16)
	if ($fx -lt 0) {
		$bx = 0; $by = 0
		[WaterMapEdges]::BestWindow($kind, $width, $height, $size, [ref]$bx, [ref]$by)
		$fx = $bx / $width; $fy = $by / $height
	}
	$x = [int][math]::Round($fx * $width); $y = [int][math]::Round($fy * $height)
	$name = Split-Path -Leaf (Split-Path -Parent (Split-Path -Parent $p))
	$share = if ($edge -gt 0) { 100.0 * $between / $edge } else { 0.0 }
	$lines += ("{0}: {1} x {2} texels, {3} on an edge, {4} of them between ({5:N1} %)" -f $name, $width, $height, $edge, $between, $share)
	if ($Out -ne "") {
		$cut = Join-Path $Out ("cut-{0}-{1}.png" -f $n, $name)
		[WaterMapEdges]::Cut($p, $x, $y, $size, 512, $cut)
		$lines += ("  cut at {0},{1} ({2} texels a side): {3}" -f $x, $y, $size, $cut)
	}
}
$lines += ("an edge: neighbours across a texel {0} grey units apart or more (of 765); the cut at {1:N4},{2:N4} of the side" -f $Threshold, $fx, $fy)
$lines | ForEach-Object { Write-Host $_ }
if ($Out -ne "") { $lines | Set-Content -LiteralPath (Join-Path $Out "water-map-edges.txt") -Encoding utf8 }
