// Direct3D 9's fixed-function pipeline as shaders, for the renderer on SDL3's GPU API (#88).
//
// The renderer's code sets Direct3D 9 state (transforms, lights, material, texture stages, fog,
// alpha test); the device (sdlgpu/Gpu9Device.cpp) packs it into the two uniform blocks below for
// every draw, and these shaders do what Direct3D 9 did with it. Compiled at build time with
// SDL_shadercross, for each backend SDL GPU has (DXIL for Direct3D 12, SPIR-V for Vulkan, MSL for
// Metal). Keep the uniform blocks in step with VSUniforms and PSUniforms in Gpu9Internal.h.
//
// Resource bindings follow SDL GPU's rules: the vertex stage's uniform block is b0 in space1; the
// fragment stage's textures and samplers are t0-t3 and s0-s3 in space2, and its uniform block is
// b0 in space3. Vertex attributes use TEXCOORD<n> semantics, n being the attribute's location.

// The matrices are Direct3D's, row by row, and multiply row vectors: mul(v, m).
#pragma pack_matrix(row_major)

#define MAX_LIGHTS 8
#define MAX_STAGES 4

// VSUniforms.flags.x
#define VSF_RHW          0x001	// pre-transformed vertices (D3DFVF_XYZRHW): x, y in pixels
#define VSF_LIGHTING     0x002	// D3DRS_LIGHTING
#define VSF_NORMALIZE    0x004	// D3DRS_NORMALIZENORMALS
#define VSF_SPECULAR     0x008	// D3DRS_SPECULARENABLE
#define VSF_LOCALVIEWER  0x010	// D3DRS_LOCALVIEWER
#define VSF_HAS_DIFFUSE  0x020	// the vertices have a diffuse color
#define VSF_HAS_SPECULAR 0x040	// and a specular color
#define VSF_COLORVERTEX  0x080	// D3DRS_COLORVERTEX

struct VSUniforms
{
	row_major float4x4 worldView;
	row_major float4x4 proj;
	row_major float4x4 texMatrix[MAX_STAGES];
	float4 rhwScaleOffset;	// pre-transformed x, y to NDC: x * s.x + s.z, y * s.y + s.w
	float4 pixelOffset;		// half a pixel in NDC (Direct3D 9's pixel centres): x, y
	float4 matDiffuse;
	float4 matAmbient;
	float4 matSpecular;
	float4 matEmissive;		// .w = specular power
	float4 globalAmbient;
	float4 lightDiffuse[MAX_LIGHTS];
	float4 lightSpecular[MAX_LIGHTS];
	float4 lightAmbient[MAX_LIGHTS];
	float4 lightPosition[MAX_LIGHTS];	// in camera space; .w = range
	float4 lightDirection[MAX_LIGHTS];	// towards the light, in camera space; .w = type
	float4 lightAttenuation[MAX_LIGHTS];	// a0, a1, a2, falloff
	float4 lightSpot[MAX_LIGHTS];		// cos(theta / 2), cos(phi / 2)
	uint4 flags;			// x: VSF_*, y: lights, z: material sources (2 bits each: diffuse, ambient, specular, emissive)
	uint4 texGen[MAX_STAGES];	// x: D3DTSS_TEXCOORDINDEX, y: D3DTSS_TEXTURETRANSFORMFLAGS, z: components of that coordinate set
	float4 fog;				// vertex fog: start, end, density, mode (D3DRS_FOGVERTEXMODE, 0 if pixel fog or none)
};

// PSUniforms.flags.x
#define PSF_SPECULAR     0x001	// add the specular color (D3DRS_SPECULARENABLE)
#define PSF_FOG          0x002	// D3DRS_FOGENABLE
#define PSF_RAW          0x004	// output the diffuse color as it is (clears)
#define PSF_FOG_SPECULAR 0x008	// the fog factor is the specular alpha (no fog mode)

struct PSUniforms
{
	uint4 stage[MAX_STAGES];	// x: color op | arg1 << 8 | arg2 << 16 | arg0 << 24, y: the same for alpha, z: texture flags, w: result arg
	float4 textureFactor;
	float4 fogColor;
	float4 fog;				// pixel fog: start, end, density, mode (D3DRS_FOGTABLEMODE)
	uint4 flags;			// x: PSF_*, y: alpha test function (0 = off), z: alpha reference (0-255)
};

// PSUniforms.stage[].z
#define TEXF_ALPHA_ONE   0x01	// the texture has no alpha (X8R8G8B8): read alpha as 1
#define TEXF_SAMPLE      0x02	// the stage has a texture to sample
#define TEXF_NULL_WHITE  0x04	// without one, D3DTA_TEXTURE reads white (else black)
#define TEXF_PROJECTED_SHIFT 4	// bits 4-7: the coordinate to divide by (D3DTTFF_PROJECTED), 0 for none

struct VSInput
{
	float4 position : TEXCOORD0;
	float3 normal : TEXCOORD1;
	float4 diffuse : TEXCOORD2;	// D3DCOLOR's bytes, B G R A
	float4 specular : TEXCOORD3;
	float4 tex0 : TEXCOORD4;
	float4 tex1 : TEXCOORD5;
	float4 tex2 : TEXCOORD6;
	float4 tex3 : TEXCOORD7;
};

struct VSOutput
{
	float4 diffuse : TEXCOORD0;
	float4 specular : TEXCOORD1;
	float4 tex0 : TEXCOORD2;
	float4 tex1 : TEXCOORD3;
	float4 tex2 : TEXCOORD4;
	float4 tex3 : TEXCOORD5;
	float2 fog : TEXCOORD6;	// x: depth for pixel fog, y: vertex fog factor
	float4 position : SV_Position;
};

#ifdef VERTEX

cbuffer VSBlock : register(b0, space1)
{
	VSUniforms vs;
};

float4 MaterialColor(uint source, float4 material, float4 diffuse, float4 specular)
{
	// D3DMCS_COLOR1 and D3DMCS_COLOR2 take the vertex's colors, if it has them (D3DRS_COLORVERTEX).
	if ((vs.flags.x & VSF_COLORVERTEX) != 0)
	{
		if (source == 1 && (vs.flags.x & VSF_HAS_DIFFUSE) != 0)
			return diffuse;
		if (source == 2 && (vs.flags.x & VSF_HAS_SPECULAR) != 0)
			return specular;
	}
	return material;
}

float4 TexCoordSet(VSInput input, uint index)
{
	switch (index)
	{
	case 0: return input.tex0;
	case 1: return input.tex1;
	case 2: return input.tex2;
	default: return input.tex3;
	}
}

float4 StageTexCoord(VSInput input, uint stage, float3 cameraPosition, float3 cameraNormal)
{
	uint4 gen = vs.texGen[stage];
	uint mode = gen.x & 0xffff0000;
	float4 tc;
	if (mode == 0x00010000)			// D3DTSS_TCI_CAMERASPACENORMAL
		tc = float4(cameraNormal, 1.0);
	else if (mode == 0x00020000)	// D3DTSS_TCI_CAMERASPACEPOSITION
		tc = float4(cameraPosition, 1.0);
	else if (mode == 0x00030000)	// D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR
	{
		float3 e = normalize(cameraPosition);
		tc = float4(e - 2.0 * dot(cameraNormal, e) * cameraNormal, 1.0);
	}
	else if (mode == 0x00040000)	// D3DTSS_TCI_SPHEREMAP
	{
		float3 e = normalize(cameraPosition);
		float3 r = e - 2.0 * dot(cameraNormal, e) * cameraNormal;
		float m = 2.0 * sqrt(r.x * r.x + r.y * r.y + (r.z + 1.0) * (r.z + 1.0));
		tc = float4(r.x / m + 0.5, -r.y / m + 0.5, 0.0, 1.0);
	}
	else
	{
		// A coordinate set of n components is extended with 1 and then 0s, as Direct3D 9 does
		// before the texture transform.
		float4 t = TexCoordSet(input, gen.x & 0xffff);
		uint n = gen.z;
		tc = float4(t.x, n > 1 ? t.y : 1.0, n > 2 ? t.z : (n == 2 ? 1.0 : 0.0), n > 3 ? t.w : (n == 3 ? 1.0 : 0.0));
	}
	if ((gen.y & 0xff) != 0)	// D3DTTFF_COUNTn: the texture transform
		tc = mul(tc, vs.texMatrix[stage]);
	return tc;
}

float FogFactor(float depth, float4 fog)
{
	float mode = fog.w;
	float f;
	if (mode == 3.0)		// D3DFOG_LINEAR
		f = (fog.y - depth) / (fog.y - fog.x);
	else if (mode == 1.0)	// D3DFOG_EXP
		f = exp(-depth * fog.z);
	else					// D3DFOG_EXP2
		f = exp(-(depth * fog.z) * (depth * fog.z));
	return saturate(f);
}

VSOutput main(VSInput input)
{
	VSOutput output;
	uint flags = vs.flags.x;
	float4 diffuse = (flags & VSF_HAS_DIFFUSE) != 0 ? input.diffuse.zyxw : float4(1.0, 1.0, 1.0, 1.0);
	// Without a specular color, its alpha (the fog factor when no fog mode is set) is 1: no fog.
	float4 specular = (flags & VSF_HAS_SPECULAR) != 0 ? input.specular.zyxw : float4(0.0, 0.0, 0.0, 1.0);
	float3 cameraPosition = float3(0.0, 0.0, 0.0);
	float3 cameraNormal = float3(0.0, 0.0, 1.0);
	float depth;

	if ((flags & VSF_RHW) != 0)
	{
		// Pre-transformed: x and y are pixels, z the depth, w is 1/w.
		float w = input.position.w != 0.0 ? 1.0 / input.position.w : 1.0;
		float2 ndc = input.position.xy * vs.rhwScaleOffset.xy + vs.rhwScaleOffset.zw;
		output.position = float4(ndc * w, input.position.z * w, w);
		depth = w;
	}
	else
	{
		float4 p = mul(float4(input.position.xyz, 1.0), vs.worldView);
		cameraPosition = p.xyz;
		cameraNormal = mul(input.normal, (float3x3)vs.worldView);
		if ((flags & VSF_NORMALIZE) != 0)
			cameraNormal = normalize(cameraNormal);
		float4 clip = mul(p, vs.proj);
		clip.xy += vs.pixelOffset.xy * clip.w;
		output.position = clip;
		depth = p.z;

		if ((flags & VSF_LIGHTING) != 0)
		{
			uint sources = vs.flags.z;
			float4 mDiffuse = MaterialColor(sources & 3, vs.matDiffuse, diffuse, specular);
			float4 mAmbient = MaterialColor((sources >> 2) & 3, vs.matAmbient, diffuse, specular);
			float4 mSpecular = MaterialColor((sources >> 4) & 3, vs.matSpecular, diffuse, specular);
			float4 mEmissive = MaterialColor((sources >> 6) & 3, float4(vs.matEmissive.xyz, 0.0), diffuse, specular);
			float power = vs.matEmissive.w;
			float3 n = cameraNormal;
			float3 eye = (flags & VSF_LOCALVIEWER) != 0 ? -normalize(cameraPosition) : float3(0.0, 0.0, -1.0);
			float3 ambient = vs.globalAmbient.rgb;
			float3 lit = float3(0.0, 0.0, 0.0);
			float3 spec = float3(0.0, 0.0, 0.0);
			// Unrolled, with no indexing by a variable: Direct3D 12's software rasterizer (WARP)
			// crashed on the loop.
			[unroll] for (uint i = 0; i < MAX_LIGHTS; i++)
			{
				if (i >= vs.flags.y)
					break;
				float type = vs.lightDirection[i].w;
				float3 l;
				float atten = 1.0;
				if (type == 3.0)	// D3DLIGHT_DIRECTIONAL
					l = vs.lightDirection[i].xyz;
				else
				{
					float3 d = vs.lightPosition[i].xyz - cameraPosition;
					float dist = length(d);
					l = d / max(dist, 1e-20);
					if (dist > vs.lightPosition[i].w)
						continue;
					float4 a = vs.lightAttenuation[i];
					atten = 1.0 / max(a.x + a.y * dist + a.z * dist * dist, 1e-20);
					if (type == 2.0)	// D3DLIGHT_SPOT
					{
						float rho = dot(-l, -vs.lightDirection[i].xyz);
						float cosTheta = vs.lightSpot[i].x, cosPhi = vs.lightSpot[i].y;
						if (rho <= cosPhi)
							atten = 0.0;
						else if (rho <= cosTheta)
							atten *= pow(saturate((rho - cosPhi) / max(cosTheta - cosPhi, 1e-20)), a.w);
					}
				}
				ambient += vs.lightAmbient[i].rgb * atten;
				float nl = dot(n, l);
				if (nl > 0.0)
				{
					lit += vs.lightDiffuse[i].rgb * (nl * atten);
					if ((flags & VSF_SPECULAR) != 0)
					{
						float nh = dot(n, normalize(l + eye));
						if (nh > 0.0)
							spec += vs.lightSpecular[i].rgb * (pow(nh, power) * atten);
					}
				}
			}
			diffuse = float4(saturate(mEmissive.rgb + mAmbient.rgb * ambient + mDiffuse.rgb * lit), saturate(mDiffuse.a));
			specular = float4(saturate(mSpecular.rgb * spec), (flags & VSF_HAS_SPECULAR) != 0 ? specular.a : 1.0);
		}
	}

	output.diffuse = diffuse;
	output.specular = specular;
	if ((flags & VSF_RHW) != 0)
	{
		output.tex0 = TexCoordSet(input, vs.texGen[0].x & 0xffff);
		output.tex1 = TexCoordSet(input, vs.texGen[1].x & 0xffff);
		output.tex2 = TexCoordSet(input, vs.texGen[2].x & 0xffff);
		output.tex3 = TexCoordSet(input, vs.texGen[3].x & 0xffff);
	}
	else
	{
		output.tex0 = StageTexCoord(input, 0, cameraPosition, cameraNormal);
		output.tex1 = StageTexCoord(input, 1, cameraPosition, cameraNormal);
		output.tex2 = StageTexCoord(input, 2, cameraPosition, cameraNormal);
		output.tex3 = StageTexCoord(input, 3, cameraPosition, cameraNormal);
	}
	output.fog = float2(depth, vs.fog.w != 0.0 ? FogFactor(depth, vs.fog) : 1.0);
	return output;
}

#endif

#ifdef FRAGMENT

Texture2D<float4> texture0 : register(t0, space2);
Texture2D<float4> texture1 : register(t1, space2);
Texture2D<float4> texture2 : register(t2, space2);
Texture2D<float4> texture3 : register(t3, space2);
SamplerState sampler0 : register(s0, space2);
SamplerState sampler1 : register(s1, space2);
SamplerState sampler2 : register(s2, space2);
SamplerState sampler3 : register(s3, space2);

cbuffer PSBlock : register(b0, space3)
{
	PSUniforms ps;
};

float4 Arg(uint a, float4 current, float4 tex, float4 diffuse, float4 specular, float4 temp)
{
	float4 r;
	switch (a & 0xf)
	{
	case 0: r = diffuse; break;			// D3DTA_DIFFUSE
	case 1: r = current; break;			// D3DTA_CURRENT
	case 2: r = tex; break;				// D3DTA_TEXTURE
	case 3: r = ps.textureFactor; break;	// D3DTA_TFACTOR
	case 4: r = specular; break;		// D3DTA_SPECULAR
	case 5: r = temp; break;			// D3DTA_TEMP
	default: r = current; break;
	}
	if ((a & 0x10) != 0)	// D3DTA_COMPLEMENT
		r = 1.0 - r;
	if ((a & 0x20) != 0)	// D3DTA_ALPHAREPLICATE
		r = r.aaaa;
	return r;
}

float4 Op(uint op, float4 a1, float4 a2, float4 a0, float4 current, float4 tex, float4 diffuse)
{
	switch (op)
	{
	case 2: return a1;							// D3DTOP_SELECTARG1
	case 3: return a2;							// D3DTOP_SELECTARG2
	case 4: return a1 * a2;						// D3DTOP_MODULATE
	case 5: return a1 * a2 * 2.0;				// D3DTOP_MODULATE2X
	case 6: return a1 * a2 * 4.0;				// D3DTOP_MODULATE4X
	case 7: return a1 + a2;						// D3DTOP_ADD
	case 8: return a1 + a2 - 0.5;				// D3DTOP_ADDSIGNED
	case 9: return (a1 + a2 - 0.5) * 2.0;		// D3DTOP_ADDSIGNED2X
	case 10: return a1 - a2;					// D3DTOP_SUBTRACT
	case 11: return a1 + a2 - a1 * a2;			// D3DTOP_ADDSMOOTH
	case 12: return lerp(a2, a1, diffuse.a);	// D3DTOP_BLENDDIFFUSEALPHA
	case 13: return lerp(a2, a1, tex.a);		// D3DTOP_BLENDTEXTUREALPHA
	case 14: return lerp(a2, a1, ps.textureFactor.a);	// D3DTOP_BLENDFACTORALPHA
	case 15: return a1 + a2 * (1.0 - tex.a);	// D3DTOP_BLENDTEXTUREALPHAPM
	case 16: return lerp(a2, a1, current.a);	// D3DTOP_BLENDCURRENTALPHA
	case 18: return float4(a1.rgb + a1.a * a2.rgb, a1.a);			// D3DTOP_MODULATEALPHA_ADDCOLOR
	case 19: return float4(a1.rgb * a2.rgb + a1.a, a1.a * a2.a);	// D3DTOP_MODULATECOLOR_ADDALPHA
	case 20: return float4((1.0 - a1.a) * a2.rgb + a1.rgb, a1.a);	// D3DTOP_MODULATEINVALPHA_ADDCOLOR
	case 21: return float4((1.0 - a1.rgb) * a2.rgb + a1.a, a1.a * a2.a);	// D3DTOP_MODULATEINVCOLOR_ADDALPHA
	case 24: return saturate(4.0 * dot(a1.rgb - 0.5, a2.rgb - 0.5)).xxxx;	// D3DTOP_DOTPRODUCT3
	case 25: return a0 + a1 * a2;				// D3DTOP_MULTIPLYADD
	case 26: return lerp(a2, a1, a0);			// D3DTOP_LERP
	default: return a1 * a2;
	}
}

float2 StageUV(uint stage, float4 tc)
{
	uint projected = (ps.stage[stage].z >> TEXF_PROJECTED_SHIFT) & 0xf;
	float2 uv = tc.xy;
	if (projected == 3)
		uv /= tc.z;
	else if (projected == 4)
		uv /= tc.w;
	else if (projected == 2)
		uv.x /= tc.y;
	return uv;
}

// Sampled with explicit gradients, taken outside the stage loop, so a stage that is skipped or
// ends the loop doesn't leave the others without derivatives.
float4 Sample(uint stage, float2 uv, float2 dx, float2 dy)
{
	float4 t;
	switch (stage)
	{
	case 0: t = texture0.SampleGrad(sampler0, uv, dx, dy); break;
	case 1: t = texture1.SampleGrad(sampler1, uv, dx, dy); break;
	case 2: t = texture2.SampleGrad(sampler2, uv, dx, dy); break;
	default: t = texture3.SampleGrad(sampler3, uv, dx, dy); break;
	}
	if ((ps.stage[stage].z & TEXF_ALPHA_ONE) != 0)
		t.a = 1.0;
	return t;
}

// A cascade: the texture stages' operations and arguments known when the shader is compiled
// (CASCADE_STAGES and C<stage>X, C<stage>Y, C<stage>W, the stage's ps.stage x, y and w), so the
// compiler drops the switches above and the stages after the last. Shaders.cmake builds one for
// each line of Cascades.txt; the general shader (no CASCADE_STAGES) reads them from ps.stage.
#ifdef CASCADE_STAGES
#ifndef C1X
#define C1X 0
#define C1Y 0
#define C1W 0
#endif
#ifndef C2X
#define C2X 0
#define C2Y 0
#define C2W 0
#endif
#ifndef C3X
#define C3X 0
#define C3Y 0
#define C3W 0
#endif
static const uint kStages = CASCADE_STAGES;
static const uint3 kCascade[MAX_STAGES] = { uint3(C0X, C0Y, C0W), uint3(C1X, C1Y, C1W), uint3(C2X, C2Y, C2W), uint3(C3X, C3Y, C3W) };
uint4 StageState(uint s) { return uint4(kCascade[s].xy, ps.stage[s].z, kCascade[s].z); }
#else
static const uint kStages = MAX_STAGES;
uint4 StageState(uint s) { return ps.stage[s]; }
#endif

float4 TexCoord(VSOutput input, uint s)
{
	switch (s)
	{
	case 0: return input.tex0;
	case 1: return input.tex1;
	case 2: return input.tex2;
	default: return input.tex3;
	}
}

float4 SampleImplicit(uint stage, float2 uv)
{
	float4 t;
	switch (stage)
	{
	case 0: t = texture0.Sample(sampler0, uv); break;
	case 1: t = texture1.Sample(sampler1, uv); break;
	case 2: t = texture2.Sample(sampler2, uv); break;
	default: t = texture3.Sample(sampler3, uv); break;
	}
	if ((ps.stage[stage].z & TEXF_ALPHA_ONE) != 0)
		t.a = 1.0;
	return t;
}

float4 main(VSOutput input) : SV_Target0
{
	float4 diffuse = input.diffuse;
	float4 specular = input.specular;
	if ((ps.flags.x & PSF_RAW) != 0)
		return diffuse;
#ifdef CASCADE_STAGES
	// Reads every input, or the compiler drops the unused ones and the input signature no longer
	// matches the vertex shader's outputs, which Direct3D 12 links by register. flags.w is always 0.
	float4 unused = (input.tex0 + input.tex1 + input.tex2 + input.tex3 + input.fog.xyxy) * (float)ps.flags.w;
	diffuse += unused;
#endif

	float4 current = diffuse;
	float4 temp = float4(0.0, 0.0, 0.0, 0.0);
	float2 uv[MAX_STAGES], uvdx[MAX_STAGES], uvdy[MAX_STAGES];
#ifdef CASCADE_STAGES
	// The stages are known: every one samples (an unset texture is the white one, and TEXF_SAMPLE
	// says to use the null colour instead), in uniform control flow, so no gradients are needed.
	float4 sampled[MAX_STAGES];
	[unroll] for (uint u = 0; u < kStages; u++)
		sampled[u] = SampleImplicit(u, StageUV(u, TexCoord(input, u)));
#else
	[unroll] for (uint u = 0; u < kStages; u++)
	{
		uv[u] = StageUV(u, TexCoord(input, u));
		uvdx[u] = ddx(uv[u]);
		uvdy[u] = ddy(uv[u]);
	}
#endif
	[unroll] for (uint s = 0; s < kStages; s++)
	{
		uint4 st = StageState(s);
		uint colorOp = st.x & 0xff;
		if (colorOp == 1)	// D3DTOP_DISABLE ends the cascade
			break;
		uint alphaOp = st.y & 0xff;
		// TEXF_SAMPLE: a texture is set and the stage reads it; otherwise TEXF_NULL_WHITE says what
		// a stage without a texture reads.
		float4 tex;
		if ((st.z & TEXF_SAMPLE) != 0)
#ifdef CASCADE_STAGES
			tex = sampled[s];
#else
			tex = Sample(s, uv[s], uvdx[s], uvdy[s]);
#endif
		else
			tex = (st.z & TEXF_NULL_WHITE) != 0 ? float4(1.0, 1.0, 1.0, 1.0) : float4(0.0, 0.0, 0.0, 1.0);

		float4 c1 = Arg((st.x >> 8) & 0xff, current, tex, diffuse, specular, temp);
		float4 c2 = Arg((st.x >> 16) & 0xff, current, tex, diffuse, specular, temp);
		float4 c0 = Arg((st.x >> 24) & 0xff, current, tex, diffuse, specular, temp);
		float4 color = Op(colorOp, c1, c2, c0, current, tex, diffuse);

		float alpha = current.a;
		if (colorOp == 24)	// D3DTOP_DOTPRODUCT3 writes alpha too
			alpha = color.a;
		else if (alphaOp != 1)
		{
			float4 a1 = Arg((st.y >> 8) & 0xff, current, tex, diffuse, specular, temp);
			float4 a2 = Arg((st.y >> 16) & 0xff, current, tex, diffuse, specular, temp);
			float4 a0 = Arg((st.y >> 24) & 0xff, current, tex, diffuse, specular, temp);
			alpha = Op(alphaOp, a1, a2, a0, current, tex, diffuse).a;
		}
		float4 result = saturate(float4(color.rgb, alpha));
		if (st.w == 5)		// D3DTSS_RESULTARG = D3DTA_TEMP
			temp = result;
		else
			current = result;
	}

	if ((ps.flags.x & PSF_SPECULAR) != 0)
		current.rgb = saturate(current.rgb + specular.rgb);

	// Alpha test, at the 8-bit precision of Direct3D 9's D3DRS_ALPHAREF.
	uint func = ps.flags.y;
	if (func != 0)
	{
		float a = floor(saturate(current.a) * 255.0 + 0.5);
		float ref = (float)ps.flags.z;
		bool pass;
		switch (func)
		{
		case 1: pass = false; break;			// D3DCMP_NEVER
		case 2: pass = a < ref; break;			// D3DCMP_LESS
		case 3: pass = a == ref; break;			// D3DCMP_EQUAL
		case 4: pass = a <= ref; break;			// D3DCMP_LESSEQUAL
		case 5: pass = a > ref; break;			// D3DCMP_GREATER
		case 6: pass = a != ref; break;			// D3DCMP_NOTEQUAL
		case 7: pass = a >= ref; break;			// D3DCMP_GREATEREQUAL
		default: pass = true; break;			// D3DCMP_ALWAYS
		}
		if (!pass)
			discard;
	}

	if ((ps.flags.x & PSF_FOG) != 0)
	{
		float f;
		if ((ps.flags.x & PSF_FOG_SPECULAR) != 0)
			f = specular.a;
		else if (ps.fog.w != 0.0)
		{
			float depth = input.fog.x;
			if (ps.fog.w == 3.0)
				f = (ps.fog.y - depth) / (ps.fog.y - ps.fog.x);
			else if (ps.fog.w == 1.0)
				f = exp(-depth * ps.fog.z);
			else
				f = exp(-(depth * ps.fog.z) * (depth * ps.fog.z));
		}
		else
			f = input.fog.y;
		current.rgb = lerp(ps.fogColor.rgb, current.rgb, saturate(f));
	}
	return current;
}

#endif
