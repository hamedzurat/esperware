<script lang="ts">
  import ArrowLeft from '@lucide/svelte/icons/arrow-left';

  let { message = 'System Failure' }: { message?: string } = $props();
</script>

<div class="relative flex min-h-screen w-full flex-col items-center justify-center overflow-hidden bg-black">
  <!-- SMPTE Content Background -->
  <div class="absolute inset-0 z-0 flex size-full flex-col">
    <div class="flex h-[84%] w-full">
      <div class="flex-1 bg-white"></div>
      <div class="bg-yellow flex-1"></div>
      <div class="bg-cyan flex-1"></div>
      <div class="bg-green flex-1"></div>
      <div class="bg-magenta flex-1"></div>
      <div class="bg-red flex-1"></div>
      <div class="bg-blue flex-1"></div>
    </div>

    <div class="flex h-[8%] w-full">
      <div class="bg-blue flex-1"></div>
      <div class="flex-1 bg-black"></div>
      <div class="bg-magenta flex-1"></div>
      <div class="flex-1 bg-black"></div>
      <div class="bg-cyan flex-1"></div>
      <div class="flex-1 bg-black"></div>
      <div class="flex-1 bg-white"></div>
    </div>

    <div class="flex h-[8%] w-full">
      <div class="bg-bright-black w-1/6"></div>
      <div class="w-1/6 bg-black"></div>
      <div class="w-1/6 bg-white"></div>
      <div class="bg-bright-black w-1/6"></div>
      <div class="bg-bright-white w-1/6"></div>
      <div class="w-1/6 bg-black"></div>
    </div>
  </div>

  <div class="relative z-20 flex w-full flex-col items-center justify-center px-4">
    <button
      onclick={() => history.back()}
      class="group neoretro-focus neoretro-border flex max-w-[95vw] cursor-pointer appearance-none flex-col items-center justify-center rounded bg-black p-4 font-[inherit] md:p-6"
    >
      <span
        class="text-on-black mb-0 block text-center font-mono text-3xl leading-none font-black tracking-wide wrap-break-word uppercase sm:text-4xl md:text-5xl lg:text-6xl"
      >
        <span class="inline-block group-hover:hidden group-focus-visible:hidden">{message}</span>
        <ArrowLeft class="hidden size-16 align-middle group-hover:inline-block group-focus-visible:inline-block" />
      </span>
      <span class="sr-only">Go back</span>
    </button>
  </div>
</div>
