#include "tcp_sender.hh"
#include "tcp_config.hh"

using namespace std;

uint64_t TCPSender::sequence_numbers_in_flight() const
{
  // Your code here.
  return this->unack_length_;
}

uint64_t TCPSender::consecutive_retransmissions() const
{
  // Your code here.
  return this->consecutive_retrans_num_;
}

void TCPSender::push( const TransmitFunction& transmit )
{
  // Your code here.
  
  string payload = string(reader().peek());
  uint64_t buf_size = payload.size() - cur_index_;
  
  if (!receiver_window_size_){
    TCPSenderMessage message {
      Wrap32::wrap(sender_base_ + unack_length_ ,isn_),
      !sender_base_ && !unack_length_,
      payload.substr(cur_index_, 1),
      false,
      false,
    };

    transmit(message);
    outstanding_seq_num_ ++;
    unack_message_.push(message);
    if (!timer_.is_running()){
      timer_.start();
    }

    cur_index_ += message.payload.size();
    unack_length_ += message.sequence_length(); 
    return;
  }
  
  while (buf_size && receiver_window_size_) {
    uint64_t payload_size = min(buf_size, 
                                min(receiver_window_size_, TCPConfig::MAX_PAYLOAD_SIZE));

    TCPSenderMessage message {
      Wrap32::wrap(sender_base_ + unack_length_ ,isn_),
      !sender_base_ && !unack_length_,
      payload.substr(cur_index_, payload_size),
      false,
      false,
    };

    std::cerr << "buffered: " << buf_size
     << ", peek: " << reader().peek()
     << ", sending: " << message.payload
     << ", cur_index: " << cur_index_
     << endl;
    transmit(message);
    outstanding_seq_num_ ++;
    unack_message_.push(message);
    if (!timer_.is_running()){
      timer_.start();
    }
    
    cur_index_ += message.payload.size();
    unack_length_ += message.sequence_length();
    buf_size -= message.payload.size();
    receiver_window_size_ -= message.payload.size();
  }
}

TCPSenderMessage TCPSender::make_empty_message() const
{
  // Your code here.
  return {
      Wrap32::wrap(sender_base_ + unack_length_ ,isn_),
      false,
      "",
      false,
      false,
    };
}

void TCPSender::receive( const TCPReceiverMessage& msg )
{
  // Your code here.
  uint64_t ackno = 0;
  receiver_window_size_ = msg.window_size;
  if (msg.ackno.has_value()) {
    ackno = msg.ackno->unwrap(isn_, sender_base_);
  }
  else {
    return;
  }
  
  if (ackno < sender_base_) {
    return;
  }

  timer_.stop();
  timer_.set_rto(initial_RTO_ms_);
  consecutive_retrans_num_ = 0;
  
  while(!unack_message_.empty()){
    TCPSenderMessage message = unack_message_.front();
    if (message.sequence_length() + sender_base_ > ackno){
      break;
    }
    unack_message_.pop();
    input_.reader().pop(message.payload.size());
    unack_length_ -= message.sequence_length();
    sender_base_ += message.sequence_length();
    cur_index_ -= (message.payload.size());
    outstanding_seq_num_ --;
  }

  if (!unack_message_.empty()){
    timer_.start();
  }
}

void TCPSender::tick( uint64_t ms_since_last_tick, const TransmitFunction& transmit )
{
  // Your code here.
  if (!timer_.is_running()){
    return ;
  }

  timer_.tick(ms_since_last_tick);
  if (timer_.is_expired()){
    timer_.stop();
    TCPSenderMessage message = unack_message_.front();

    if (!receiver_window_size_){  
      uint64_t rto = timer_.get_rto();
      timer_.set_rto(rto << 1);     
      consecutive_retrans_num_ ++;
    }

    transmit(message);
    timer_.start();  
  }
}
