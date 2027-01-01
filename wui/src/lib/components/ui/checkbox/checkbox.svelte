<script lang="ts">
  import { cn, type Color, type WithoutChildrenOrChild } from '#lib/utils.ts';
  import { Checkbox as CheckboxPrimitive } from 'bits-ui';

  let {
    ref = $bindable(null),
    color,
    checked = $bindable(false),
    indeterminate = $bindable(false),
    class: className,
    ...restProps
  }: WithoutChildrenOrChild<CheckboxPrimitive.RootProps> & {
    color: Color;
  } = $props();
</script>

<CheckboxPrimitive.Root
  bind:ref
  data-slot="checkbox"
  data-color={color}
  class={cn(
    'peer neoretro-border focus-visible:neoretro-focus disabled:neoretro-disable aria-invalid:border-red relative flex size-4 shrink-0 cursor-pointer items-center justify-center rounded transition-none after:absolute after:-inset-x-3 after:-inset-y-1 disabled:border-current',
    // Check style shared by all marks: empty shows the surface behind it, marked is a solid fill
    checked || indeterminate ? 'bg-clr' : 'bg-transparent',
    className,
  )}
  bind:checked
  bind:indeterminate
  {...restProps}
>
  {#snippet children({ indeterminate })}
    <div data-slot="checkbox-indicator" class="flex size-full items-center justify-center">
      {#if indeterminate}
        <div class="bg-on-clr h-1 w-2"></div>
      {/if}
    </div>
  {/snippet}
</CheckboxPrimitive.Root>
