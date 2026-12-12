// One triangle that covers the whole back buffer.

float4 main(uint _vertexId : SV_VertexID) : SV_Position
{
  const float2 corner = float2(float((_vertexId << 1u) & 2u), float(_vertexId & 2u));
  return float4(corner * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
}
