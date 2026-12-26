#!/usr/bin/perl
use strict;
use warnings;

my ($endian, $in, $out) = @ARGV;
die "usage: mkpexfont.pl little|big in.src out.phont\n"
	unless defined $out && ($endian eq 'little' || $endian eq 'big');

sub i32 { pack($endian eq 'big' ? 'N' : 'V', $_[0] & 0xffffffff) }
sub f32 {
	my $bits = unpack('V', pack('f', $_[0]));
	return i32($bits);
}

open(my $fh, '<', $in) or die "$in: $!\n";
my $src = do { local $/; <$fh> };
close($fh);
$src =~ s/#.*$//mg;
$src =~ s/"([^"]*)"/$1/g;

my ($name) = $src =~ /FONTNAME\s+(\S+)/ or die "no FONTNAME\n";
my ($top) = $src =~ /\bTOP\s+([-\d.]+)/ or die "no TOP\n";
my ($bottom) = $src =~ /\bBOTTOM\s+([-\d.]+)/ or die "no BOTTOM\n";
my ($numch) = $src =~ /NUM_CH\s+(\d+)/;
$numch = 128 unless defined $numch;
my ($numprops) = $src =~ /PROPERTIES\s+(\d+)/;
$numprops = 0 unless defined $numprops;
my @props;
my ($propsrc) = split(/INDEX\s+\d+\s+STROKE/, $src);
while ($propsrc =~ /\(\s*(\S+)\s+(\S+)\s*\)/g) {
	push(@props, [$1, $2]);
}
die "property count mismatch\n" unless @props == $numprops;

my @glyph;
for my $i (0 .. $numch - 1) {
	$glyph[$i] = { center => 0, right => 0, paths => [], left => 0, rspace => 0 };
}
while ($src =~ /INDEX\s+(\d+)\s+STROKE\s+(\d+)\s+CENTER\s+([-\d.]+)\s+RIGHT\s+([-\d.]+)(.*?)(?=INDEX\s+\d+\s+STROKE|BEARING|\z)/gs) {
	my ($idx, $nstroke, $center, $right, $body) = ($1, $2, $3, $4, $5);
	my $g = $glyph[$idx] or die "INDEX $idx out of range\n";
	$g->{center} = $center;
	$g->{right} = $right;
	while ($body =~ /\b(OPEN|CLOSE)\s+(\d+)\s+((?:\([-\d.]+\s+[-\d.]+\)\s*)+)/g) {
		my ($flag, $n, $pts) = ($1, $2, $3);
		my @pts;
		while ($pts =~ /\(([-\d.]+)\s+([-\d.]+)\)/g) {
			push(@pts, [$1, $2]);
		}
		die "point count mismatch at INDEX $idx\n" unless @pts == $n;
		push(@{$g->{paths}}, { closed => ($flag eq 'CLOSE'), pts => \@pts });
	}
	die "stroke count mismatch at INDEX $idx\n"
		unless @{$g->{paths}} == $nstroke;
}
while ($src =~ /BEARING\s+(\d+)\s+L_SPACE\s+([-\d.]+)\s+WIDTH\s+[-\d.]+\s+R_SPACE\s+([-\d.]+)/g) {
	my $g = $glyph[$1] or die "BEARING $1 out of range\n";
	$g->{left} = $2;
	$g->{rspace} = $3;
}

my $maxwidth = 0;
for my $g (@glyph) {
	$g->{center} += $g->{left};
	$g->{right} += $g->{left} + $g->{rspace};
	$maxwidth = $g->{right} if $g->{right} > $maxwidth;
	for my $p (@{$g->{paths}}) {
		$_->[0] += $g->{left} for @{$p->{pts}};
	}
	$g->{nvert} = 0;
	$g->{nvert} += @{$_->{pts}} for @{$g->{paths}};
	$g->{present} = (@{$g->{paths}} || $g->{center} != 0 || $g->{right} != 0);
}

my $startprops = 0x100;
my $startdispatch = $startprops + 160 * $numprops;
my $startpath = $startdispatch + 12 * $numch;

open(my $of, '>', $out) or die "$out: $!\n";
binmode($of);
# font_header: magic, name[80], top, bottom, max_width,
# num_ch, num_props, properties pointer
my $head = i32(0x70686e74) . pack('a80', $name)
	. f32($top) . f32($bottom) . f32($maxwidth)
	. i32($numch) . i32($numprops) . i32(0);
print $of $head;
print $of "\0" x ($startprops - length($head));
for my $p (@props) {
	print $of pack('a80', $p->[0]), pack('a80', $p->[1]);
}
my $offset = $startpath;
for my $g (@glyph) {
	print $of f32($g->{center}), f32($g->{right});
	if ($g->{present}) {
		print $of i32($offset);
		$offset += 12 + 8 * @{$g->{paths}} + 8 * $g->{nvert};
	} else {
		print $of i32(0);
	}
}
for my $g (@glyph) {
	next unless $g->{present};
	print $of i32(0), i32(scalar @{$g->{paths}}), i32($g->{nvert});
	for my $p (@{$g->{paths}}) {
		print $of i32(scalar @{$p->{pts}}), i32($p->{closed} ? 1 : 0);
		for my $pt (@{$p->{pts}}) {
			print $of f32($pt->[0]), f32($pt->[1]);
		}
	}
}
close($of) or die "$out: $!\n";
