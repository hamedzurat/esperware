<script lang="ts">
  import { Badge } from '#lib/components/ui/badge/index.ts';
  import { Button } from '#lib/components/ui/button/index.ts';
  import * as Card from '#lib/components/ui/card/index.ts';
  import { Slider } from '#lib/components/ui/slider/index.ts';

  import type { ThemeOption } from './themes.ts';

  let { item }: { item: ThemeOption } = $props();
  let range = $state([60]);

  const colors = ['black', 'red', 'green', 'yellow', 'blue', 'magenta', 'cyan', 'white'];
  const names = [...colors, ...colors.map((color) => `bright-${color}`)];
  // Tailwind resolves --color-* on :root, so point them at this theme's palette again for the components inside.
  const scope = [
    '--color-background:var(--primary-background)',
    '--color-foreground:var(--primary-foreground)',
    ...names.map((name) => `--color-${name}:var(--${name});--color-on-${name}:var(--text-on-${name})`),
  ].join(';');
  const bars = [
    { color: 'red', height: 'h-3/5' },
    { color: 'yellow', height: 'h-4/5' },
    { color: 'green', height: 'h-2/5' },
    { color: 'cyan', height: 'h-3/4' },
    { color: 'blue', height: 'h-full' },
    { color: 'magenta', height: 'h-1/2' },
  ];
</script>

<div
  data-theme={item.id}
  style={scope}
  class="neoretro-border bg-background text-foreground flex flex-col gap-2 overflow-hidden rounded p-3 md:gap-3 md:p-4"
>
  <div class="flex items-center justify-between gap-2">
    <p class="truncate font-black md:text-lg">{item.label}</p>
    <Badge color="bright-black">{item.mode}</Badge>
  </div>
  <p class="text-sm">Body text on the page background.</p>
  <Card.Root color="white" class="hidden gap-0 py-2 md:flex md:py-3">
    <Card.Content class="text-sm">Card surface with <b>bold text</b></Card.Content>
  </Card.Root>
  <div class="flex flex-wrap gap-2">
    <Button size="sm" color="blue">Save</Button>
    <Button size="sm" color="white">Cancel</Button>
    <Button size="sm" color="red">Delete</Button>
    <Button size="sm" color="green" class="hidden md:inline-flex">Done</Button>
    <Button size="sm" color="yellow" class="hidden md:inline-flex">Warn</Button>
  </div>
  <Slider color="blue" bind:value={range} aria-label="Sample range" class="shrink-0 py-1" />
  <p class="text-red text-sm font-bold">This field is required</p>
  <div class="hidden h-20 items-end gap-2 md:flex">
    {#each bars as bar (bar.color)}
      <span class={`neoretro-border flex-1 ${bar.height}`} style={`background-color:var(--${bar.color});`}></span>
    {/each}
  </div>
</div>
