import type {SidebarsConfig} from '@docusaurus/plugin-content-docs';

const sidebars: SidebarsConfig = {
  main: [
    'intro',
    'install',
    'quickstart',
    {
      type: 'category',
      label: 'Image',
      items: [
        'image/open-and-inspect',
        'image/encode-formats',
        'image/resize',
        'image/resizer',
        'image/geometry',
        'image/channels-and-alpha',
        'image/exif-orientation',
        'image/premultiplied-alpha',
        'image/untrusted-input',
      ],
    },
    {
      type: 'category',
      label: 'Font',
      items: ['font/render-text', 'font/persian-and-arabic', 'font/glyphs-and-shaping', 'font/finding-fonts', 'font/variable-fonts', 'font/text-size', 'font/subsetting'],
    },
    {
      type: 'category',
      label: 'Canvas',
      items: ['canvas/canvas-basics', 'canvas/shapes-and-colors', 'canvas/blending-and-masks', 'canvas/vector-outlines', 'canvas/matrix-and-bounds'],
    },
    {
      type: 'category',
      label: 'Processing',
      items: [
        'processing/filters',
        'processing/convolve',
        'processing/guided-filter',
        'processing/tone',
        'processing/look-up-tables',
        'processing/in-place-editing',
        'processing/color-spaces',
        'processing/threshold',
        'processing/morphology',
        'processing/warp',
        'processing/components',
        'processing/regions',
        'processing/superpixels',
        'processing/metrics',
      ],
    },
    {
      type: 'category',
      label: 'zlib',
      items: ['zlib/compress-decompress'],
    },
    {
      type: 'category',
      label: 'Runtime',
      items: ['runtime/simd-and-threads', 'runtime/logging'],
    },
    {
      type: 'category',
      label: 'Integrations',
      items: [
        {
          type: 'category',
          label: 'Python',
          items: ['interop/numpy', 'interop/pillow', 'interop/dlpack'],
        },
      ],
    },
    {
      type: 'category',
      label: 'Benchmarks',
      items: [
        'benchmarks/overview',
        'benchmarks/method',
        'benchmarks/decoding',
        'benchmarks/encoding',
        'benchmarks/resizing',
        'benchmarks/editing',
        'benchmarks/scaling',
        'benchmarks/fonts',
        'benchmarks/install-size',
      ],
    },
  ],
};

export default sidebars;
