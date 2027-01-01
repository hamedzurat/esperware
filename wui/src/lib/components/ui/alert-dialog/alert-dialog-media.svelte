<script lang="ts">
  import { cn, type WithElementRef } from '#lib/utils.ts';
  import type { HTMLAttributes } from 'svelte/elements';

  let {
    ref = $bindable(null),
    class: className,
    children,
    ...restProps
  }: WithElementRef<HTMLAttributes<HTMLDivElement>> = $props();
</script>

<div
  bind:this={ref}
  data-slot="alert-dialog-media"
  class={cn(
    'neoretro-clr neoretro-border mb-2 inline-flex size-16 items-center justify-center rounded [&_svg:not([class*=size-])]:size-8',
    className,
  )}
  {...restProps}
>
  {@render children?.()}
</div>
