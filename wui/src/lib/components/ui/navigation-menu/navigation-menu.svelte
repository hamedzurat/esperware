<script lang="ts">
  import { cn, type Color } from '#lib/utils.ts';
  import { NavigationMenu as NavigationMenuPrimitive } from 'bits-ui';
  import { setContext } from 'svelte';

  import NavigationMenuViewport from './navigation-menu-viewport.svelte';

  let {
    ref = $bindable(null),
    class: className,
    viewport = true,
    color,
    noShadow = false,
    children,
    ...restProps
  }: NavigationMenuPrimitive.RootProps & {
    viewport?: boolean;
    color: Color;
    noShadow?: boolean;
  } = $props();

  setContext('navigationMenuColor', () => color);
  setContext('navigationMenuNoShadow', () => noShadow);
</script>

<NavigationMenuPrimitive.Root
  bind:ref
  data-slot="navigation-menu"
  data-viewport={viewport}
  data-color={color}
  class={cn(
    'group/navigation-menu neoretro-border neoretro-clr relative z-10 flex h-10 max-w-max flex-1 items-center justify-center rounded px-2',
    noShadow ? '' : 'neoretro-shadow',
    className,
  )}
  {...restProps}
>
  {@render children?.()}

  {#if viewport}
    <NavigationMenuViewport />
  {/if}
</NavigationMenuPrimitive.Root>
