<script lang="ts">
  import { cn, type Color, type WithElementRef } from '#lib/utils.ts';
  import type { HTMLAttributes } from 'svelte/elements';

  let {
    ref = $bindable(null),
    class: className,
    children,
    variant = 'default',
    color,
    ...restProps
  }: WithElementRef<HTMLAttributes<HTMLDivElement>> & {
    variant?: 'default' | 'icon' | 'image';
    color?: Color;
  } = $props();
</script>

<div
  bind:this={ref}
  data-slot="item-media"
  data-variant={variant}
  data-color={color}
  class={cn(
    'flex shrink-0 items-center justify-center gap-2 *:pointer-events-none group-has-data-[slot=item-description]/item:translate-y-0.5 group-has-data-[slot=item-description]/item:self-start',
    variant === 'default' && 'bg-transparent',
    variant === 'icon' && "neoretro-border size-8 rounded [&>svg:not([class*='size-'])]:size-4",
    variant === 'image' && 'neoretro-border size-10 overflow-hidden rounded [&>img]:size-full [&>img]:object-cover',
    // The default variant is transparent, so it keeps the item's text colour.
    color && variant !== 'default' && 'neoretro-clr',
    className,
  )}
  {...restProps}
>
  {@render children?.()}
</div>
