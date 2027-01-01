<script lang="ts">
  import { cn } from '#lib/utils.ts';
  import { NavigationMenu as NavigationMenuPrimitive } from 'bits-ui';
  import { getContext } from 'svelte';

  let { ref = $bindable(null), class: className, ...restProps }: NavigationMenuPrimitive.ViewportProps = $props();

  const getColor = getContext<() => string>('navigationMenuColor');
  const getNoShadow = getContext<() => boolean>('navigationMenuNoShadow');
</script>

<div class={cn('absolute top-full left-0 isolate z-50 flex justify-center')}>
  <NavigationMenuPrimitive.Viewport
    bind:ref
    data-slot="navigation-menu-viewport"
    data-color={getColor()}
    class={cn(
      'neoretro-border neoretro-clr neoretro-animate relative z-50 mt-1.5 h-(--bits-navigation-menu-viewport-height) w-full overflow-hidden rounded md:w-(--bits-navigation-menu-viewport-width)',
      getNoShadow() ? '' : 'neoretro-shadow',
      className,
    )}
    {...restProps}
  />
</div>
