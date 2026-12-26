import {defineConfig} from 'vite'
import react from '@vitejs/plugin-react'
export default defineConfig({base:'./',plugins:[react()],build:{target:'safari16',modulePreload:false,rolldownOptions:{output:{format:'iife',codeSplitting:false}}}})
