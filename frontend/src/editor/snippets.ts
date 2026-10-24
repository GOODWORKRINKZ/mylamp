import auroraSource from "../../../resources/demo/aurora.lux?raw";
import cometSource from "../../../resources/demo/comet.lux?raw";
import noiseFireSource from "../../../resources/demo/noise-fire.lux?raw";
import plasmaSource from "../../../resources/demo/plasma.lux?raw";
import pulseSource from "../../../resources/demo/pulse.lux?raw";
import rainSource from "../../../resources/demo/rain.lux?raw";

export type StarterSnippet = {
  id: string;
  name: string;
  description: string;
  source: string;
};

// Demo effects live in resources/demo/*.lux so the firmware tests compile exactly
// the code that the UI offers.
export const starterSnippets: StarterSnippet[] = [
  {
    id: "comet",
    name: "Комета",
    description: "Две кометы навстречу, субпиксельное движение и затухающие хвосты.",
    source: cometSource.trim(),
  },
  {
    id: "aurora",
    name: "Северное сияние",
    description: "Занавесы света на шуме, звёзды и плавный вход.",
    source: auroraSource.trim(),
  },
  {
    id: "noise-fire",
    name: "Огонь",
    description: "Пламя без шва на шуме, угольки взлетают и гаснут.",
    source: noiseFireSource.trim(),
  },
  {
    id: "rain",
    name: "Дождь",
    description: "Капли с разной скоростью, следы и всплески у нижнего края.",
    source: rainSource.trim(),
  },
  {
    id: "pulse",
    name: "Пульс",
    description: "Кольца расходятся по цилиндру без шва, сердце бьётся в ритме.",
    source: pulseSource.trim(),
  },
  {
    id: "rainbow",
    name: "Радуга",
    description: "Две синусоиды в противофазе крутятся навстречу.",
    source: `effect "double_rainbow"

palette rainbow_pal {
  K = rgb(255, 0, 0)
  O = rgb(255, 127, 0)
  G = rgb(255, 255, 0)
  Z = rgb(0, 255, 0)
  g = rgb(0, 255, 255)
  S = rgb(0, 0, 255)
  F = rgb(127, 0, 255)
}

sprite fwd_strip palette rainbow_pal {
  bitmap """
  K
  O
  G
  Z
  g
  S
  F
  """
}

sprite rev_strip palette rainbow_pal {
  bitmap """
  F
  S
  g
  Z
  G
  O
  K
  """
}

for k = 0; k < 32; k = k + 1 {
  layer wave_up {
    use fwd_strip
    x = k
    y = 4 + 4 * sin(k * pi / 16 + t * 3)
    smooth = 1
    z = 1
  }
  layer wave_down {
    use rev_strip
    x = k
    y = 4 - 4 * sin(k * pi / 16 - t * 3)
    smooth = 1
    z = 1
  }
}`,
  },
  {
    id: "plasma",
    name: "Плазма",
    description: "Переливы на sin и cos, частоты кратны 2·pi — без шва.",
    source: plasmaSource.trim(),
  },
  {
    id: "mario",
    name: "Марио",
    description: "8-битный Марио шагает по цилиндру.",
    source: `effect "mario"

palette mario_pal {
  R = rgb(170, 85, 0)
  S = rgb(255, 0, 0)
  B = rgb(255, 170, 0)
  W = rgb(85, 85, 0)
  K = rgb(170, 170, 0)
  G = rgb(255, 85, 0)
}

sprite mario palette mario_pal {
  frame f0 {
    bitmap """
    ...SSSSS....
    ..SSSSSSSSS.
    ..RRRBBRB...
    .RBRBBBKBBB.
    .RBRRBBBRBBB
    .RRBBBBKRRR.
    ...BBBBBBB..
    ..RRSRRR....
    .RRRSRRSRWW.
    RRRRSSSSRRRR
    BBRGBSSBGRBB
    BBBSSSSSSBBB
    BBGSSSSSSGBB
    ..SSS..SSS..
    .WRR....RRW.
    RRRW....WRRR
    """
  }
  frame f1 {
    bitmap """
    .....SSSSS.....
    ....SSSSSSSSS..
    ....RRRBBRB....
    ...RBRBBBKBBB..
    ...RBKRBBBKBBB.
    ...RRBBBBKRRR..
    .....BBBBBBB...
    ..RRRRGSRR.....
    BBRRRRSSSRRRBBB
    BBB.RRSBSSSRRBB
    BB..SSSSSSS..R.
    ...SSSSSSSSSRW.
    ..SSSSSSSSSSRW.
    .RRSSS...SSSRW.
    .RRR...........
    ..RRW..........
    """
  }
  frame f2 {
    bitmap """
    ..SSSSS....
    .SSSSSSSSS.
    .RRRBBRB...
    RBRBBBKBBB.
    RBRRBBBRBBB
    RRBBBBKRRR.
    ..BBBBBBB..
    .RRGRRR....
    RRRRSSRR...
    RRRSSBSSB..
    RRRRSSSSS..
    SRRBBBSSS..
    .SRBBGSS...
    ..SSSRRR...
    ..RRRRRRR..
    ..RRRR.....
    """
  }
}

layer mario1 {
  use mario
  x = t * 5
  y = 0
  frame = (t * 5) % 3
  smooth = 1
}`,
  },
  {
    id: "snake",
    name: "Змейка",
    description: "Волна из точек с плавным движением и свечением.",
    source: `effect "snake"

canvas {
  fade = 0.6
}

sprite dot {
  bitmap """
  #
  """
}

for j = 0; j < 10; j = j + 1 {
  layer seg {
    use dot
    color hsv(j * 30 + t * 40, 1, 1)
    x = sin(t * 2 + j * 0.6) * 12 + 16
    y = cos(t * 2 + j * 0.6) * 6 + 8
    scale = 1 + (j % 2)
    smooth = 1
    blend = add
  }
}`,
  },
];
