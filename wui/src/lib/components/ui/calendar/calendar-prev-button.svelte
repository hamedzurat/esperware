<script lang="ts">
  import ChevronLeftIcon from '@lucide/svelte/icons/chevron-left';
  import { buttonVariants } from '#lib/components/ui/button/index.ts';
  import { cn } from '#lib/utils.ts';
  import { Calendar as CalendarPrimitive } from 'bits-ui';
  import { getContext } from 'svelte';

  let { ref = $bindable(null), class: className, children, ...restProps }: CalendarPrimitive.PrevButtonProps = $props();

  const getColors = getContext<() => { navColor: string }>('calendarColors');
</script>

{#snippet Fallback()}
  <ChevronLeftIcon class="size-5" />
{/snippet}

<CalendarPrimitive.PrevButton
  bind:ref
  data-pressable
  data-color={getColors().navColor}
  class={cn(
    buttonVariants({ size: 'icon', noShadow: false }),
    'size-(--cell-size) p-0 select-none rtl:rotate-180 [&_svg]:size-5',
    className,
  )}
  children={children || Fallback}
  {...restProps}
/>
