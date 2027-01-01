<script lang="ts">
  import { cn, type Color, type WithElementRef } from '#lib/utils.ts';
  import type { Snippet } from 'svelte';
  import { createAttachmentKey } from 'svelte/attachments';
  import type { HTMLAttributes } from 'svelte/elements';

  const refAttachmentKey = createAttachmentKey();

  let {
    ref = $bindable(null),
    class: className,
    color,
    child,
    children,
    ...restProps
  }: WithElementRef<HTMLAttributes<HTMLDivElement>> & {
    color: Color;
    child?: Snippet<[{ props: Record<string, unknown> }]>;
  } = $props();
</script>

{#if child}
  {@render child({
    props: {
      ...restProps,
      [refAttachmentKey]: (node: HTMLDivElement) => {
        ref = node;
        return () => {
          ref = null;
        };
      },
      class: cn(
        "rounded neoretro-shadow neoretro-border neoretro-clr flex items-center gap-2 px-4 text-sm font-medium [&_svg:not([class*='size-'])]:size-4 [&_svg]:pointer-events-none",
        className,
      ),
      'data-color': color,
      'data-slot': 'button-group-text',
    },
  })}
{:else}
  <div
    bind:this={ref}
    data-slot="button-group-text"
    data-color={color}
    class={cn(
      "neoretro-shadow neoretro-border neoretro-clr flex items-center gap-2 rounded px-4 text-sm font-medium [&_svg]:pointer-events-none [&_svg:not([class*='size-'])]:size-4",
      className,
    )}
    {...restProps}
  >
    {@render children?.()}
  </div>
{/if}
