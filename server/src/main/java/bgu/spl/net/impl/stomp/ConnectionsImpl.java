package bgu.spl.net.impl.stomp;


import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CopyOnWriteArrayList;
import java.util.concurrent.atomic.AtomicInteger;

import bgu.spl.net.api.Commands;
import bgu.spl.net.impl.data.Database;
import bgu.spl.net.srv.ConnectionHandler;
import bgu.spl.net.srv.Connections;

public class ConnectionsImpl implements Connections <String> {
    ConcurrentHashMap<Integer, ConnectionHandler<String>> connectionHandlerMap; // connectionId -> its handler
    ConcurrentHashMap<String, ConcurrentHashMap<Integer, Integer>> subscribeMap; // channelName -> subscribers(connection id -> subscription id)
    ConcurrentHashMap<Integer, CopyOnWriteArrayList<String>> eachSubscribeChannelsMap; // connectionId -> channels
    AtomicInteger msgId;


    public ConnectionsImpl()
    {
        connectionHandlerMap = new ConcurrentHashMap<>();
        subscribeMap = new ConcurrentHashMap<>();
        eachSubscribeChannelsMap = new ConcurrentHashMap<>();
        msgId = new AtomicInteger(0);
    }

    @Override
    public boolean addConnectionHandler(int connectionId, ConnectionHandler<String> toAdd)
    {
        if(isExist(connectionId)) return false;
        connectionHandlerMap.put(Integer.valueOf(connectionId), toAdd);
        return true;
    }

    public void addClientStringoChannel(int connectionId, String channel, int subId)
    {   //if(!subscribeMap.containsKey(channel)) throw new IllegalArgumentException("There is no such a channel");; -- check
        subscribeMap.computeIfAbsent(channel, lamb -> new ConcurrentHashMap<>()).put(connectionId, subId);
        addChannelStringoClient(connectionId, channel);
        
    }

    private void addChannelStringoClient(int connectionId, String channel)
    {
        eachSubscribeChannelsMap.computeIfAbsent(connectionId, lamb -> new CopyOnWriteArrayList<>()).add(channel);
    }
    @Override
    public boolean send(int connectionId, String msg) 
    {
        ConnectionHandler<String> handler = connectionHandlerMap.get(Integer.valueOf(connectionId));
        if(handler == null) return false;
        handler.send(msg);
        return true;
    }

    @Override
    public void send(String channel, String msg) 
    {
        if(!subscribeMap.containsKey(channel)) throw new IllegalArgumentException("There is no such a channel");
        int messageId = msgId.incrementAndGet();
        ConcurrentHashMap<Integer, Integer> list = subscribeMap.get(channel);
        for(Map.Entry<Integer, Integer> entry : list.entrySet())
        {   String msgToSend = Commands.ServerCommands.MESSAGE + "\n";
            int subId = entry.getValue() ;
            msgToSend += "subscription:" + subId + "\n";
            msgToSend += "message-id:" + messageId + "\n";
            msgToSend += "destination:" + channel + "\n\n";
            msgToSend += msg + "\n\u0000";
            send(entry.getKey(), msgToSend); // to-do check if exception is needed in case that the send() has failed
        }
    }

    @Override
    public void disconnect(int connectionId) 
    {
        
        connectionHandlerMap.remove(Integer.valueOf(connectionId));
        CopyOnWriteArrayList<String> channels = eachSubscribeChannelsMap.get(connectionId);
        if(channels == null) return;
        for(String currChannel : channels)
        {
            subscribeMap.get(currChannel).remove(Integer.valueOf(connectionId));
        }
        eachSubscribeChannelsMap.remove(connectionId);
        Database.getInstance().logout(connectionId);
    }
    private boolean isExist(int connectionId)
    {
        return connectionHandlerMap.containsKey(Integer.valueOf(connectionId));
    }

    @Override
    public void subscribe(String channel, int subId, int connectionId)
    {   
        addClientStringoChannel(connectionId,channel, subId);
    }
    @Override
    public void unsubscribe(String channel, int connectionId)
    {
        subscribeMap.get(channel).remove(connectionId);
        eachSubscribeChannelsMap.get(connectionId).remove(channel);
    }

}
