// The loader's three shaders: positions come in ready (clip space).
struct VSIn  { float4 pos : POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };
struct VSOut { float4 pos : POSITION; float4 col : COLOR0; float2 uv : TEXCOORD0; };

VSOut VS(VSIn i)
{
    VSOut o;
    o.pos = i.pos;
    o.col = i.col;
    o.uv = i.uv;
    return o;
}

float4 PSColour(VSOut i) : COLOR
{
    return i.col;
}

sampler text : register(s0);

float4 PSText(VSOut i) : COLOR
{
    return float4(i.col.rgb, i.col.a * tex2D(text, i.uv).r);
}
