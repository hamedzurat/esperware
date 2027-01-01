<script lang="ts">
  import { cn } from '#lib/utils.ts';
  import { Label as LabelPrimitive } from 'bits-ui';

  let { ref = $bindable(null), class: className, ...restProps }: LabelPrimitive.RootProps = $props();
</script>

<LabelPrimitive.Root
  bind:ref
  data-slot="label"
  class={cn(
    'peer-disabled:neoretro-disable text-sm leading-none font-medium',
    (restProps.for || restProps.onclick) && 'cursor-pointer',
    className,
  )}
  {...restProps}
/>
