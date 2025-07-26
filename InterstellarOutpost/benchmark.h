#ifndef _included_benchmark_h
#define _included_benchmark_h

class BenchMark
{
  protected:
    char m_filename[512];
    float m_timer;
    bool m_recording;

    LList<char*> m_dxDiag;

    char* BuildTimeIndex();
    char* BuildBenchmark();
    bool BuildDxDiag();

  public:
    BenchMark();
    ~BenchMark();

    void RequestDXDiag();

    void Begin();
    void Advance();
    void End();
    void Upload();
};

#endif
