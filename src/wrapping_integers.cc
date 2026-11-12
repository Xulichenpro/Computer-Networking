#include "wrapping_integers.hh"

using namespace std;

Wrap32 Wrap32::wrap( uint64_t n, Wrap32 zero_point )
{
  // Your code here.
  return zero_point + (uint32_t)( n );
}

uint64_t Wrap32::unwrap( Wrap32 zero_point, uint64_t checkpoint ) const
{
  // Your code here.
  uint64_t higher = checkpoint >> 32, min_delta = ~0, res = 0;
  uint32_t zero_ptr = zero_point.get_raw_value();
  uint64_t offset = (uint64_t)( this->raw_value_ - zero_ptr );

  for ( int i = -1; i <= 1; i++ ) {
    uint64_t tmp_res = ( ( higher + i ) << 32 ) + offset;
    uint64_t tmp_delta = tmp_res > checkpoint ? tmp_res - checkpoint : checkpoint - tmp_res;
    if ( tmp_delta < min_delta ) {
      min_delta = tmp_delta;
      res = tmp_res;
    }
  }

  return res;
}
