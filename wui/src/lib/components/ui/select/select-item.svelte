<script lang="ts">
  import { cn, type WithoutChild } from '#lib/utils.ts';
  import { Select as SelectPrimitive } from 'bits-ui';
  import { getContext } from 'svelte';

  let {
    ref = $bindable(null),
    class: className,
    value,
    label,
    children: childrenProp,
    ...restProps
  }: WithoutChild<SelectPrimitive.ItemProps> = $props();

  const getColor = getContext<() => string>('selectColor');
</script>

<SelectPrimitive.Item
  bind:ref
  {value}
  {label}
  data-slot="select-item"
  data-hover-color={getColor()}
  class={cn(
    "neoretro-focus hover:bg-on-clr-hover hover:text-clr-hover hover:selection:bg-clr-hover hover:selection:text-on-clr-hover data-highlighted:bg-on-clr-hover data-highlighted:text-clr-hover data-highlighted:selection:bg-clr-hover data-highlighted:selection:text-on-clr-hover data-selected:bg-bright-black data-selected:text-on-bright-black data-selected:data-highlighted:bg-on-clr-hover data-selected:data-highlighted:text-clr-hover data-disabled:neoretro-disable relative flex w-full cursor-pointer items-center gap-2 rounded px-2 py-1.5 text-sm outline-none select-none [&_svg]:pointer-events-none [&_svg]:shrink-0 [&_svg:not([class*='size-'])]:size-4 *:[span]:last:flex *:[span]:last:items-center *:[span]:last:gap-2",
    className,
  )}
  {...restProps}
>
  {#snippet children({ selected, highlighted })}
    {#if childrenProp}
      {@render childrenProp({ selected, highlighted })}
    {:else}
      {label || value}
    {/if}
  {/snippet}
</SelectPrimitive.Item>
