#include "tcp_receiver.hh"

#include <algorithm>
#include <utility>

void TCPReceiver::receive( TCPSenderMessage message )
{
  if ( message.RST ) {
    reader().set_error();
    return;
  }
  if ( reader().has_error() || writer().is_closed() ) {
    return;
  }

  if ( message.SYN && !isn_ ) {
    isn_ = message.seqno;
  }
  if ( !isn_ || ( message.SYN && message.seqno != *isn_ ) ) {
    return;
  }

  // Absolute sequence number zero belongs to SYN, before the first stream byte.
  const uint64_t checkpoint = writer().bytes_pushed() + 1;
  const uint64_t payload_seqno = message.SYN ? 1 : message.seqno.unwrap( *isn_, checkpoint );
  if ( payload_seqno != 0 ) {
    reassembler_.insert( payload_seqno - 1, std::move( message.payload ), message.FIN );
  }
}

TCPReceiverMessage TCPReceiver::send() const
{
  std::optional<Wrap32> ackno;
  if ( isn_ ) {
    ackno = Wrap32::wrap( writer().bytes_pushed() + 1 + writer().is_closed(), *isn_ );
  }

  const auto window_size = static_cast<uint16_t>( std::min<uint64_t>( writer().available_capacity(), UINT16_MAX ) );
  return { ackno, window_size, reader().has_error() };
}
