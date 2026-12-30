#!/usr/bin/perl
use strict;
use warnings;

my $maxcolors = 224;
my $name = "logo_marcus";

while (@ARGV && $ARGV[0] =~ /^-/) {
	my $opt = shift @ARGV;
	if ($opt eq "-n") {
		$name = shift @ARGV or die "pnmtologo: -n needs a name\n";
	} else {
		die "usage: pnmtologo.pl [-n name] file.ppm\n";
	}
}
my $file = shift @ARGV or die "usage: pnmtologo.pl [-n name] file.ppm\n";
open(my $fh, "<", $file) or die "pnmtologo: $file: $!\n";
binmode($fh);
local $/;
my $data = <$fh>;
close($fh);

my @tok;
my $pos = 0;
while (@tok < 4) {
	while ($pos < length($data)) {
		my $ch = substr($data, $pos, 1);
		if ($ch =~ /\s/) { $pos++; next; }
		if ($ch eq "#") {
			my $nl = index($data, "\n", $pos);
			$pos = $nl < 0 ? length($data) : $nl + 1;
			next;
		}
		last;
	}
	die "pnmtologo: $file: not a P3/P6 PPM\n" if $pos >= length($data);
	my $start = $pos;
	$pos++ while $pos < length($data) && substr($data, $pos, 1) !~ /[\s#]/;
	push @tok, substr($data, $start, $pos - $start);
}
my ($magic, $w, $h, $maxval) = @tok;
die "pnmtologo: $file: not a P3/P6 PPM\n"
	unless $magic =~ /\AP[36]\z/ && $w =~ /\A\d+\z/ && $h =~ /\A\d+\z/
	&& $maxval =~ /\A\d+\z/ && $w > 0 && $h > 0;
die "pnmtologo: bad maxval $maxval\n" if $maxval < 1 || $maxval > 65535;

my @px;
if ($magic eq "P6") {
	if (substr($data, $pos, 2) eq "\r\n") { $pos += 2; }
	elsif (substr($data, $pos, 1) =~ /\s/) { $pos++; }
	else { die "pnmtologo: $file: not a P3/P6 PPM\n"; }
	my $rest = substr($data, $pos);
	my $bps = $maxval > 255 ? 2 : 1;
	die "pnmtologo: short raster\n" if length($rest) < $w * $h * 3 * $bps;
	for (my $i = 0; $i < $w * $h * 3; $i++) {
		my $v = $bps == 1 ? ord(substr($rest, $i, 1))
				   : unpack("n", substr($rest, $i * 2, 2));
		push @px, int($v * 255 / $maxval + 0.5);
	}
} else {
	my $rest = substr($data, $pos);
	$rest =~ s/#[^\n]*//g;
	@px = map { int($_ * 255 / $maxval + 0.5) }
		grep { length } split(/\s+/, $rest);
	die "pnmtologo: short raster\n" if @px < $w * $h * 3;
}

my %hist;
for (my $i = 0; $i < $w * $h; $i++) {
	$hist{pack("C3", @px[$i * 3 .. $i * 3 + 2])}++;
}

my @palette;
if (keys %hist <= $maxcolors) {
	@palette = sort keys %hist;
} else {
	my @boxes = ([sort keys %hist]);
	while (@boxes < $maxcolors) {
		my ($bi, $chan, $range) = (-1, 0, -1);
		for (my $i = 0; $i < @boxes; $i++) {
			next if @{$boxes[$i]} < 2;
			for my $c (0 .. 2) {
				my ($lo, $hi) = (255, 0);
				for my $col (@{$boxes[$i]}) {
					my $v = ord(substr($col, $c, 1));
					$lo = $v if $v < $lo;
					$hi = $v if $v > $hi;
				}
				if ($hi - $lo > $range) {
					($bi, $chan, $range) = ($i, $c, $hi - $lo);
				}
			}
		}
		last if $bi < 0;
		my @sorted = sort {
			ord(substr($a, $chan, 1)) <=> ord(substr($b, $chan, 1))
				|| $a cmp $b
		} @{$boxes[$bi]};
		my $total = 0;
		$total += $hist{$_} for @sorted;
		my ($acc, $mid) = (0, 0);
		for my $i (0 .. $#sorted) {
			$acc += $hist{$sorted[$i]};
			if ($acc * 2 >= $total) { $mid = $i; last; }
		}
		$mid = $#sorted - 1 if $mid >= $#sorted;
		splice(@boxes, $bi, 1,
		       [@sorted[0 .. $mid]], [@sorted[$mid + 1 .. $#sorted]]);
	}
	for my $box (@boxes) {
		my @sum = (0, 0, 0);
		my $n = 0;
		for my $col (@$box) {
			my @c = unpack("C3", $col);
			$sum[$_] += $c[$_] * $hist{$col} for 0 .. 2;
			$n += $hist{$col};
		}
		push @palette, pack("C3", map { int($_ / $n + 0.5) } @sum);
	}
}

my %index;
for my $i (0 .. $#palette) {
	$index{$palette[$i]} = $i;
}
my @data;
for (my $i = 0; $i < $w * $h; $i++) {
	my $col = pack("C3", @px[$i * 3 .. $i * 3 + 2]);
	if (exists $index{$col}) {
		push @data, $index{$col};
	} else {
		my @c = unpack("C3", $col);
		my ($best, $bestdist) = (0, ~0);
		for my $j (0 .. $#palette) {
			my @p = unpack("C3", $palette[$j]);
			my $d = ($c[0] - $p[0])**2 + ($c[1] - $p[1])**2 +
				($c[2] - $p[2])**2;
			if ($d < $bestdist) { ($best, $bestdist) = ($j, $d); }
		}
		push @data, $best;
	}
}

my $guard = uc($name) . "_H";
print "#ifndef $guard\n#define $guard\n\n";
print "#define " . uc($name) . "_WIDTH $w\n";
print "#define " . uc($name) . "_HEIGHT $h\n";
print "#define " . uc($name) . "_COLORS " . scalar(@palette) . "\n\n";
print "static const unsigned char ${name}_palette[" . scalar(@palette) . "][3] = {\n";
for my $col (@palette) {
	printf "\t{%d, %d, %d},\n", unpack("C3", $col);
}
print "};\n\n";
print "static const unsigned char ${name}_data[" . ($w * $h) . "] = {\n";
for (my $y = 0; $y < $h; $y++) {
	print "\t" . join(", ", @data[$y * $w .. $y * $w + $w - 1]) . ",\n";
}
print "};\n\n#endif\n";
