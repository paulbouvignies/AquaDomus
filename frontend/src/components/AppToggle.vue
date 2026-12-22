<script setup lang="ts">
defineProps<{ modelValue: boolean }>()
defineEmits<{ 'update:modelValue': [boolean] }>()
</script>

<template>
  <button
    type="button" role="switch" :aria-checked="modelValue"
    @click="$emit('update:modelValue', !modelValue)"
    class="group shrink-0 w-[52px] h-11 flex items-center"
  >
    <span class="relative block w-full h-[30px] rounded-full transition group-hover:opacity-85" :class="modelValue ? 'bg-water' : 'bg-track'">
      <span class="absolute top-[3px] left-[3px] w-6 h-6 rounded-full bg-surface transition-transform" :class="{ 'translate-x-[22px]': modelValue }" />
    </span>
  </button>
</template>
