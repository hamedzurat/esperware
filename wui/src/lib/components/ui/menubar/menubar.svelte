<script lang="ts">
  import { cn, type Color } from '#lib/utils.ts';
  import { Menubar as MenubarPrimitive } from 'bits-ui';
  import { setContext } from 'svelte';

  let {
    ref = $bindable(null),
    class: className,
    color,
    value = $bindable(''),
    ...restProps
  }: MenubarPrimitive.RootProps & {
    color: Color;
  } = $props();

  setContext('menubarColor', () => color);
</script>

<MenubarPrimitive.Root
  bind:ref
  bind:value
  data-slot="menubar"
  data-color={color}
  class={cn('neoretro-shadow neoretro-border neoretro-clr flex h-10 items-center gap-1 rounded p-1', className)}
  {...restProps}
/>
