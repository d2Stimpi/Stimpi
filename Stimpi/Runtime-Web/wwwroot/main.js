import { dotnet } from './_framework/dotnet.js';

const { runMain } = await dotnet
	.withModuleConfig({ canvas: document.getElementById('canvas') })	// Needed by SDL to create the WebGL context
	.create();
await runMain();
