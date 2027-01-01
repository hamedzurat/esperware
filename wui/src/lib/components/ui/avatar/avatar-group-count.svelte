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
  data-slot="avatar-group-count"
  class={cn(
    'neoretro-clr neoretro-border relative flex size-8 shrink-0 items-center justify-center rounded text-sm [&>svg]:size-4',
    className,
  )}
  {...restProps}
>
  {@render children?.()}
</div>
