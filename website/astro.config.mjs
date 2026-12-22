import { defineConfig } from 'astro/config';
import starlight from '@astrojs/starlight';

export default defineConfig({
  site: 'https://miyako.github.io',
  base: '/Moonshine',
  trailingSlash: 'always',
  integrations: [
    starlight({
      title: 'Moonshine for 4D',
      description: 'Offline speech to text for 4D applications.',
      logo: { src: './src/assets/logo.png' },
      favicon: '/favicon.svg',
      customCss: ['./src/styles/theme.css'],
      social: [{ icon: 'github', label: 'GitHub', href: 'https://github.com/miyako/Moonshine' }],
      sidebar: [
        { label: 'Tutorial', items: [{ autogenerate: { directory: 'tutorial' } }] },
        { label: 'Documentation', items: [{ autogenerate: { directory: 'docs' } }] },
      ],
    }),
  ],
});
